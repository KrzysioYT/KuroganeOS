"""Bounded QMP and serial helpers for disposable KuroganeOS qualification VMs."""
from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path
import re
import select
import shutil
import subprocess
import time


def firmware():
    code = os.environ.get('OVMF_CODE')
    variables = os.environ.get('OVMF_VARS')
    candidates = [Path('/usr/share/OVMF/OVMF_CODE_4M.fd'), Path('/usr/share/OVMF/OVMF_CODE.fd')]
    if shutil.which('brew'):
        prefix = subprocess.check_output(['brew', '--prefix', 'qemu'], text=True).strip()
        candidates.append(Path(prefix) / 'share/qemu/edk2-x86_64-code.fd')
    if not code:
        code = next((str(p) for p in candidates if p.is_file()), None)
    if code and not variables:
        p = Path(code)
        name = {'OVMF_CODE_4M.fd': 'OVMF_VARS_4M.fd', 'OVMF_CODE.fd': 'OVMF_VARS.fd',
                'edk2-x86_64-code.fd': 'edk2-i386-vars.fd'}.get(p.name)
        if name:
            variables = str(p.with_name(name))
    if not code or not variables or not Path(code).is_file() or not Path(variables).is_file():
        raise RuntimeError('set OVMF_CODE and OVMF_VARS to a matched firmware pair')
    return code, variables


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def wait_marker(serial, marker, process, deadline, offset=0):
    while time.monotonic() < deadline:
        text = serial.read_text(errors='replace') if serial.exists() else ''
        if re.search(r'PANIC_BEGIN|FATAL ERROR|\[TEST\] installer_complete: FAIL', text):
            raise RuntimeError(f'guest reported failure; inspect {serial}')
        position = text.find(marker, offset)
        if position >= 0:
            return position + len(marker)
        if process.poll() is not None:
            raise RuntimeError('QEMU exited before ' + marker)
        time.sleep(.1)
    raise TimeoutError('waiting for ' + marker)


class QMP:
    def __init__(self, process):
        self.input = process.stdin
        self.output = process.stdout
        self.pending = bytearray()
        if 'QMP' not in self.read(time.monotonic() + 10):
            raise RuntimeError('missing QMP greeting')
        self.command('qmp_capabilities')

    def read(self, deadline):
        while b'\n' not in self.pending:
            readable, _, _ = select.select([self.output], [], [], max(0, deadline - time.monotonic()))
            if not readable:
                raise TimeoutError('waiting for QMP reply')
            chunk = os.read(self.output.fileno(), 65536)
            if not chunk:
                raise RuntimeError('QMP disconnected')
            self.pending.extend(chunk)
        line, _, self.pending = self.pending.partition(b'\n')
        return json.loads(line)

    def command(self, name, arguments=None):
        request = {'execute': name, 'arguments': arguments or {}}
        self.input.write((json.dumps(request) + '\n').encode())
        self.input.flush()
        deadline = time.monotonic() + 10
        while True:
            response = self.read(deadline)
            if 'error' in response:
                raise RuntimeError(response['error'])
            if 'return' in response:
                return response['return']

    def key(self, key):
        self.command('send-key', {'keys': [{'type': 'qcode', 'data': key}], 'hold-time': 100})
        time.sleep(.2)


@contextmanager
def monitored_vm(command, log):
    with log.open('wb') as errors, subprocess.Popen(
            [*command, '-qmp', 'stdio'], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=errors) as process:
        try:
            yield process, QMP(process)
        finally:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
