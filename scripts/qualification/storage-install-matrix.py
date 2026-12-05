#!/usr/bin/env python3
"""Install on each of three attached disk backends and cold boot the selected disk."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

from qemu_guest import digest, firmware, monitored_vm, wait_marker

DEVICES = {
    'AHCI': 'ide-hd,drive=ahci,bus=ide.0',
    'NVMe': 'nvme,drive=nvme,serial=KURO-NVME',
    'USB': 'usb-storage,drive=usb_disk,bus=xhci.0,port=1,serial=KURO-USB',
}
DRIVE_IDS = {'AHCI': 'ahci', 'NVMe': 'nvme', 'USB': 'usb_disk'}


def boot_command(directory, serial, code, variables):
    vars_copy = directory / (serial.stem + '-vars.fd')
    shutil.copyfile(variables, vars_copy)
    return ['qemu-system-x86_64', '-machine', 'q35,accel=tcg', '-cpu', 'max', '-smp', '4',
            '-m', '1024', '-net', 'none', '-display', 'none', '-monitor', 'none',
            '-no-shutdown', '-no-reboot', '-serial', f'file:{serial}',
            '-drive', f'if=pflash,format=raw,unit=0,readonly=on,file={code}',
            '-drive', f'if=pflash,format=raw,unit=1,file={vars_copy}', '-device', 'qemu-xhci,id=xhci']


def attach(backend, disk, boot=False):
    return ['-drive', f'if=none,id={DRIVE_IDS[backend]},format=raw,file={disk}',
            '-device', DEVICES[backend] + (',bootindex=1' if boot else '')]


class Serial:
    def __init__(self, path, process, timeout):
        self.path = path
        self.process = process
        self.deadline = time.monotonic() + timeout
        self.cursor = 0

    def expect(self, marker):
        self.cursor = wait_marker(self.path, marker, self.process, self.deadline, self.cursor)

    def displayed_backend(self):
        self.expect('installer: displayed target backend ')
        start = self.cursor
        self.expect('\n')
        return self.path.read_text(errors='replace')[start:self.cursor].strip()


def qualify(iso, output, target, timeout):
    code, variables = firmware()
    output.mkdir()
    with tempfile.TemporaryDirectory(prefix='ku-install-matrix-') as scratch:
        directory = Path(scratch)
        serial = output / 'install-serial.log'
        command = boot_command(directory, serial, code, variables)
        command.extend(['-drive', f'if=none,id=cd,media=cdrom,readonly=on,file={iso}',
                        '-device', 'ide-cd,drive=cd,bus=ide.1,bootindex=1'])
        disks = {}
        for backend in DEVICES:
            disk = directory / (backend + '.img')
            with disk.open('xb') as stream:
                stream.truncate(512 * 1024 * 1024)
                stream.seek(24 * 1024)
                stream.write(backend.encode('ascii'))
            disks[backend] = disk
            command.extend(attach(backend, disk))
        before = {backend: digest(disk) for backend, disk in disks.items()}
        with monitored_vm(command, output / 'install-qemu.log') as (process, qmp):
            console = Serial(serial, process, timeout)
            console.expect('installer block devices: 3')
            console.expect('installer: select setup mode:')
            qmp.key('down')
            qmp.key('ret')
            for marker in ('select language:', 'enter username:', 'select password mode:'):
                console.expect('installer: ' + marker)
                qmp.key('ret')
            # Inspect a complete rotation so a missing or duplicated backend fails
            # even when the requested target happens to be the default choice.
            order = []
            for _ in DEVICES:
                order.append(console.displayed_backend())
                qmp.key('down')
            if set(order) != set(DEVICES):
                raise RuntimeError(f'incomplete installer target list: {order}')
            for expected in order:
                if console.displayed_backend() != expected:
                    raise RuntimeError('installer target changed during selection')
                if expected == target:
                    break
                qmp.key('down')
            qmp.key('ret')
            console.expect('installer: type INSTALL to confirm:')
            for key in 'install':
                qmp.key(key)
                console.expect('installer: type INSTALL to confirm:')
            qmp.key('ret')
            console.expect('[TEST] installer_confirmation: PASS')
            console.expect('[TEST] installer_complete: PASS')
            console.expect('installer stage 9/9: installation complete')
        after_install = {backend: digest(disk) for backend, disk in disks.items()}
        if {b for b in DEVICES if before[b] != after_install[b]} != {target}:
            raise RuntimeError('only the selected disk should have changed')
        verification = subprocess.check_output(
            ['sgdisk', '--verify', str(disks[target])], text=True, env={**os.environ, 'LC_ALL': 'C'}
        )
        if 'No problems found.' not in verification:
            raise RuntimeError('installed GPT failed verification: ' + verification)
        serial = output / 'disk-only-serial.log'
        command = boot_command(directory, serial, code, variables)
        command.extend(attach(target, disks[target], boot=True))
        with monitored_vm(command, output / 'disk-only-qemu.log') as (process, qmp):
            console = Serial(serial, process, timeout)
            console.expect('[TEST] installed_first_boot: PASS')
            console.expect('[TEST] installed_account_profile: PASS')
            qmp.key('ret')
            console.expect('[SESSION] flux_home_first_frame: PASS')
            console.expect('[TEST] red_flux_login_to_desktop: PASS')
        result = {'target': target, 'display_order': order, 'before': before,
                  'after_install': after_install, 'after_first_boot': digest(disks[target])}
        (output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
        print(f'{target}: selected from three disks; other disks preserved; disk-only Home: PASS',
              flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--iso', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--timeout', type=int, default=240)
    parser.add_argument('--backend', choices=DEVICES, action='append')
    args = parser.parse_args()
    if not args.iso.is_file() or not 60 <= args.timeout <= 300:
        parser.error('specify an ISO file and a timeout of 60..300 seconds per boot')
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    for target in dict.fromkeys(args.backend or DEVICES):
        qualify(args.iso.resolve(), output / target, target, args.timeout)


if __name__ == '__main__':
    main()
