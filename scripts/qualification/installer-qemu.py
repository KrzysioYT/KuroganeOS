#!/usr/bin/env python3
"""Install ISO onto a newly created file, then boot that disk twice without ISO."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

from qemu_guest import digest, firmware, monitored_vm, wait_marker

ROOT = Path(__file__).resolve().parents[2]
INSTALLED_PROFILE = '[TEST] installed_account_profile: PASS'
BAD_PASSWORD = '[TEST] installed_login_bad_password_rejected: PASS'
GOOD_PASSWORD = '[TEST] installed_login_password: PASS'
SESSION_CREATED = '[SESSION] flux_session_create: PASS'
HOME_FRAME = '[SESSION] flux_home_first_frame: PASS'
DESKTOP = '[TEST] red_flux_login_to_desktop: PASS'
INVALID_PROFILE = '[TEST] installed_account_profile_invalid_blocked: PASS'
REJECTED_PROFILE = '[TEST] installed_login_invalid_profile_rejected: PASS'
# Public keyboard fixture for disposable VM disks; never accept real passwords.
FIXTURE_PASSWORD = 'flux8'


def saved_theme(text):
    values = [int(value) for value in re.findall(r'^\[SETTINGS\] theme_saved=(\d+)\r?$', text, re.M)]
    if len(values) != 2 or values[0] == values[1] or values[-1] == 0:
        raise RuntimeError('expected two distinct theme changes ending in a nondefault theme')
    return values[-1]


def saved_text_scale(text):
    values = [int(value) for value in re.findall(
        r'^\[SETTINGS\] text_scale_saved=(\d+)\r?$', text, re.M)]
    if len(values) != 1 or values[0] not in (125, 150, 200):
        raise RuntimeError('expected one persisted nondefault text scale')
    return values[0]


def verify_password_login(text, rejected_first):
    sequence = [INSTALLED_PROFILE]
    if rejected_first:
        sequence.append(BAD_PASSWORD)
    sequence.extend([GOOD_PASSWORD, SESSION_CREATED, HOME_FRAME, DESKTOP])
    watched = set(sequence) | {BAD_PASSWORD}
    # Serial writes from different guest processes may meet without a line
    # separator (e.g. "profile: PASS[TEST] broker: PASS"). Recognize the
    # complete event tokens by their byte offsets, not by whole log lines.
    # Reject duplicates, omissions and wrong order exactly as before.
    matches = []
    for marker in watched:
        matches.extend((match.start(), marker)
                       for match in re.finditer(re.escape(marker), text))
    events = [marker for _, marker in sorted(matches)]
    if events != sequence:
        raise RuntimeError(
            'installed password login did not reject/authenticate in order; '
            f'observed={events!r}')


def validate_dock_record(payload):
    """Reject malformed, stale, or checksum-damaged persisted Dock records."""
    if len(payload) != 13 or payload[1:9] != bytes((0xD8, 1, 3, 2, 4, 5, 6, 7)):
        raise RuntimeError('Dock profile: installed order does not match UI move')
    if (payload[0] & 1) == 0:
        raise RuntimeError('Dock profile: HOME pin was lost')
    checksum = 2166136261
    for byte in payload[:9]:
        checksum = ((checksum ^ byte) * 16777619) & 0xFFFFFFFF
    if payload[9:] != checksum.to_bytes(4, 'little'):
        raise RuntimeError('Dock profile: on-disk checksum is invalid')


def installed_root_image(disk, env):
    partition = subprocess.check_output(
        ['sgdisk', '--info=2', str(disk)], text=True, env=dict(env, LC_ALL='C'))
    match = re.search(r'^First sector: (\d+)\b', partition, re.M)
    if not match or "Partition name: 'Kurogane Root'" not in partition:
        raise RuntimeError('missing installed FAT32 root partition')
    offset = int(match[1]) * 512
    if not 0 < offset < disk.stat().st_size:
        raise RuntimeError('invalid installed root partition offset')
    return f'{disk}@@{offset}'


def verify_dock_profile(disk, env):
    """Independently inspect the binary Dock record on the installed FAT32."""
    image = installed_root_image(disk, env)
    payload = subprocess.check_output(
        ['mtype', '-i', image, '::/home/desktop.cfg'], env=env)
    validate_dock_record(payload)
    print('[installer-qemu] installed Dock profile bytes and checksum: PASS',
          flush=True)


def disk_boot_command(disk, log_dir, timeout):
    return ['bash', str(ROOT / 'scripts/smoke-uefi-iso-qemu.sh'), str(disk),
            '--disk', '--persistent-disk', '--smp', '4', '--nic', 'none', '--no-ps2',
            '--usb-keyboard', '--usb-tablet', '--timeout', str(timeout),
            '--log-dir', str(log_dir)]


def send_keys_after(cmd, marker, keys):
    for key in keys:
        cmd.extend(['--send-key-after-marker-count', marker, '1', key])


def verify_missing_profile(disk, output, env, timeout):
    # Modify only a new copy of the just-installed disposable disk, never a
    # device or the disk used to demonstrate the successful installation.
    damaged = output / 'missing-profile.img'
    original_hash = digest(disk)
    with disk.open('rb') as source, damaged.open('xb') as copy:
        shutil.copyfileobj(source, copy)
    subprocess.run(
        ['mdel', '-i', installed_root_image(damaged, env), '::/etc/user.cfg', '::/etc/locale.cfg'],
        check=True, env=env)
    log_dir = output / 'missing-profile-boot'
    cmd = disk_boot_command(damaged, log_dir, timeout)
    cmd.extend([
        '--send-key-after-marker', INVALID_PROFILE, 'ret',
        '--require-marker', INVALID_PROFILE,
        '--require-marker', REJECTED_PROFILE,
        '--require-marker', '[ACCOUNTD] installed_profile_invalid: FAIL',
        '--screendump-after-marker', REJECTED_PROFILE, str(output / 'missing-profile.ppm'),
    ])
    with (output / 'missing-profile-runner.log').open('wb') as log:
        subprocess.run(cmd, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
    text = (log_dir / 'serial.log').read_text(errors='replace')
    if any(marker in text for marker in (
            'PANIC_BEGIN', 'FATAL ERROR', '[TEST] live_login_profile: PASS',
            INSTALLED_PROFILE, SESSION_CREATED, HOME_FRAME, DESKTOP)):
        raise RuntimeError('damaged installation booted a session or suffered a fatal fault')
    if digest(disk) != original_hash:
        raise RuntimeError('successful installation disk changed during profile fault test')
    print('[installer-qemu] missing installed profile: Login refused the session: PASS',
          flush=True)


def verify_damaged_settings(disk, output, env, timeout, password_profile):
    damaged = output / 'damaged-settings.img'
    with disk.open('rb') as source, damaged.open('xb') as copy:
        shutil.copyfileobj(source, copy)
    image = installed_root_image(damaged, env)
    overwritten = {}
    with tempfile.TemporaryDirectory(prefix='kuro-settings-') as scratch:
        fixture = Path(scratch) / 'damaged.db'
        for name in ('settings.db', 'settings.bak'):
            guest_path = f'::/{name}'
            original = subprocess.check_output(['mtype', '-i', image, guest_path], env=env)
            if original[:4] != b'1TSK':
                raise RuntimeError(f'expected a Settings DB generation at {guest_path}')
            payload = bytes([original[0] ^ 1]) + original[1:]
            overwritten[guest_path] = payload
            fixture.write_bytes(payload)
            subprocess.run(['mcopy', '-o', '-i', image, str(fixture), guest_path],
                           check=True, env=env)

    log_dir = output / 'damaged-settings-boot'
    cmd = disk_boot_command(damaged, log_dir, timeout)
    send_keys_after(cmd, INSTALLED_PROFILE, [*FIXTURE_PASSWORD, 'ret'] if password_profile else ['ret'])
    cmd.extend([
        '--send-key-after-marker', '[TEST] desktop_launcher_ring3: PASS', 'ctrl+alt+f7',
        '--require-marker', '[SETTINGS] persistent_store_unavailable',
        '--require-marker', '[TEST] settings_service_online: PASS',
        '--require-marker', HOME_FRAME,
        '--require-marker', DESKTOP,
        '--require-marker', '[SETTINGS] damaged_store_notice',
        '--require-marker', '[TEST] desktop_settings_real: PASS',
        '--screendump-after-marker', '[TEST] desktop_settings_real: PASS',
        str(output / 'damaged-settings.ppm'),
    ])
    if password_profile:
        cmd.extend(['--require-marker', GOOD_PASSWORD])
    runner_log = output / 'damaged-settings-runner.log'
    try:
        with runner_log.open('wb') as log:
            subprocess.run(cmd, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
    except subprocess.CalledProcessError:
        print('\n'.join(runner_log.read_text(errors='replace').splitlines()[-100:]), flush=True)
        raise
    text = (log_dir / 'serial.log').read_text(errors='replace')
    if re.search(r'PANIC_BEGIN|FATAL ERROR|\[(?:TEST|SESSION)\][^\n]*: FAIL', text):
        raise RuntimeError('damaged Settings store stopped the desktop')
    for guest_path, expected in overwritten.items():
        actual = subprocess.check_output(['mtype', '-i', image, guest_path], env=env)
        if actual != expected:
            raise RuntimeError(f'damaged Settings generation was overwritten: {guest_path}')
    print('[installer-qemu] damaged Settings: desktop usable and both generations preserved: PASS',
          flush=True)


def verify_read_only_target_recovery(iso, output, code, variables, timeout, transport="virtio"):
    disk = output / 'readonly-target.img'
    with disk.open('xb') as stream:
        stream.truncate(64 * 1024 * 1024)
    original_hash = digest(disk)
    vars_copy = output / 'readonly-vars.fd'
    shutil.copyfile(variables, vars_copy)
    serial = output / 'readonly-serial.log'
    device = {'virtio': 'virtio-blk-pci,drive=target',
              'usb': 'usb-storage,bus=xhci.0,drive=target'}[transport]
    command = ['qemu-system-x86_64', '-machine', 'q35,accel=tcg,i8042=off',
        '-cpu', 'max', '-smp', '4', '-m', '1024',
        '-drive', f'if=pflash,format=raw,unit=0,readonly=on,file={code}',
        '-drive', f'if=pflash,format=raw,unit=1,file={vars_copy}',
        '-drive', f'if=none,id=target,format=raw,file={disk},readonly=on',
        '-drive', f'if=none,id=cd,media=cdrom,readonly=on,file={iso}',
        '-device', 'ide-cd,drive=cd,bus=ide.1,bootindex=1',
        '-device', 'qemu-xhci,id=xhci', '-device', 'usb-kbd,bus=xhci.0',
        '-device', 'usb-tablet,bus=xhci.0', '-device', device,
        '-net', 'none', '-display', 'none',
        '-serial', f'file:{serial}', '-monitor', 'none',
        '-no-reboot', '-no-shutdown']
    with monitored_vm(command, output / 'readonly-qemu.log') as (process, qmp):
        deadline = time.monotonic() + timeout
        wait_marker(serial, 'installer: select setup mode:', process, deadline)
        qmp.key('down')
        qmp.key('ret')
        while time.monotonic() < deadline:
            text = serial.read_text(errors='replace') if serial.exists() else ''
            if 'installer: select language:' in text:
                raise RuntimeError(
                    f'read-only {transport} target entered destructive installation setup')
            if '[TEST] installer_target_disk_unavailable: PASS' in text:
                break
            if process.poll() is not None:
                raise RuntimeError(
                    'QEMU exited before read-only target recovery')
            time.sleep(.1)
        else:
            raise TimeoutError('waiting for read-only target fallback')
        if '[TEST] live_package_root: PASS' not in text:
            raise RuntimeError('read-only target did not enter the live session')
        qmp.key('ret')
        wait_marker(serial, '[TEST] live_login_profile: PASS', process, deadline)
        qmp.key('ret')
        wait_marker(serial, DESKTOP, process, deadline)
        if digest(disk) != original_hash:
            raise RuntimeError('read-only target changed during recovery')
        print(f'[installer-qemu] read-only {transport} target -> live recovery and Home: PASS',
              flush=True)


def verify_removable_target(iso, output, code, variables, timeout, with_spare):
    scenario = 'replacement' if with_spare else 'last-disk'
    serial = output / f'{scenario}-serial.log'
    with tempfile.TemporaryDirectory(prefix='ku-detach-') as scratch:
        directory = Path(scratch)
        vars_copy = directory / 'vars.fd'
        shutil.copyfile(variables, vars_copy)
        command = ['qemu-system-x86_64', '-machine', 'q35,accel=tcg', '-cpu', 'max',
                   '-smp', '4', '-m', '1024', '-display', 'none', '-monitor', 'none',
                   '-net', 'none', '-no-shutdown', '-no-reboot', '-serial', f'file:{serial}',
                   '-drive', f'if=pflash,format=raw,unit=0,readonly=on,file={code}',
                   '-drive', f'if=pflash,format=raw,unit=1,file={vars_copy}',
                   '-drive', f'if=none,id=cd,media=cdrom,readonly=on,file={iso}',
                   '-device', 'ide-cd,drive=cd,bus=ide.1,bootindex=1',
                   '-device', 'qemu-xhci,id=usb']
        disks = {}
        for name in (('original', 'replacement', 'spare') if with_spare else ('original',)):
            disk = directory / f'{name}.img'
            with disk.open('xb') as stream:
                stream.truncate(64 * 1024 * 1024)
                stream.seek(24 * 1024)
                stream.write(name.encode('ascii'))
            disks[name] = disk
            command.extend(['-drive', f'if=none,id={name},format=raw,file={disk}'])
        hashes = {name: digest(disk) for name, disk in disks.items()}
        command.extend(['-device', 'usb-storage,id=selected,port=1,bus=usb.0,'
                                   'drive=original,serial=KURO-TEST'])
        if with_spare:
            command.extend(['-device', 'ide-hd,drive=spare,bus=ide.0'])
        with monitored_vm(command, output / f'{scenario}-qemu.log') as (process, qmp):
            deadline = time.monotonic() + timeout
            cursor = 0

            def expect(marker):
                nonlocal cursor
                cursor = wait_marker(serial, marker, process, deadline, cursor)

            def select_usb():
                expect('installer: displayed target backend ')
                start = cursor
                expect('\n')
                backend = serial.read_text(errors='replace')[start:cursor].strip()
                if backend == 'AHCI':
                    qmp.key('down')
                    expect('installer: displayed target backend USB')
                elif backend != 'USB':
                    raise RuntimeError(f'unexpected disk in selection: {backend!r}')
                qmp.key('ret')
                expect('installer: type INSTALL to confirm:')

            expect('installer: select setup mode:')
            qmp.key('down')
            qmp.key('ret')
            for marker in ('select language:', 'enter username:', 'select password mode:'):
                expect('installer: ' + marker)
                qmp.key('ret')
            select_usb()
            for key in 'install':
                qmp.key(key)
                expect('installer: type INSTALL to confirm:')
            qmp.command('device_del', {'id': 'selected'})
            expect('installer: selected disk changed; discarded confirmation')
            if with_spare:
                expect('installer: displayed target backend AHCI')
                qmp.command('device_add', {'driver': 'usb-storage', 'id': 'new_target',
                            'port': '1', 'bus': 'usb.0', 'drive': 'replacement',
                            'serial': 'KURO-TEST'})
                expect('[TEST] xhci_mass_storage_read10: PASS')
                qmp.key('down')
                expect('installer: displayed target backend USB')
                qmp.key('ret')
                expect('installer: type INSTALL to confirm:')
                # A bare Enter on the replacement must not reuse the previous INSTALL.
                qmp.key('ret')
                expect('installer: type INSTALL to confirm:')
                qmp.key('esc')
                expect('[TEST] installer_cancel_safe: PASS')
            else:
                expect('[TEST] installer_target_disk_unavailable: PASS')
                qmp.key('ret')
                expect('[TEST] live_login_profile: PASS')
                qmp.key('ret')
                expect(DESKTOP)
        text = serial.read_text(errors='replace')
        if any(marker in text for marker in ('[TEST] installer_confirmation: PASS',
                   'installer stage 1/9:', 'PANIC_BEGIN', 'FATAL ERROR')):
            raise RuntimeError(f'{scenario}: unintended partitioning or guest fatal error')
        after = {name: digest(disk) for name, disk in disks.items()}
        if after != hashes:
            raise RuntimeError(f'{scenario}: disk contents changed before confirmation')
        (output / f'{scenario}-hashes.json').write_text(
            json.dumps({'before': hashes, 'after': after}, indent=2) + '\n')
        print(f'[installer-qemu] {scenario}: selection invalidated, disks preserved: PASS',
              flush=True)


def verify_mounted_usb_root(image, output, code, variables, timeout):
    serial = output / 'mounted-root-serial.log'
    with tempfile.TemporaryDirectory(prefix='ku-root-') as scratch:
        directory = Path(scratch)
        vars_copy = directory / 'vars.fd'
        shutil.copyfile(variables, vars_copy)
        command = ['qemu-system-x86_64', '-machine', 'q35,accel=tcg,i8042=off', '-cpu', 'max',
                   '-smp', '4', '-m', '1024', '-display', 'none', '-monitor', 'none',
                   '-net', 'none', '-no-shutdown', '-no-reboot', '-serial', f'file:{serial}',
                   '-drive', f'if=pflash,format=raw,unit=0,readonly=on,file={code}',
                   '-drive', f'if=pflash,format=raw,unit=1,file={vars_copy}',
                   '-device', 'qemu-xhci,id=usb', '-device', 'usb-kbd,bus=usb.0,port=2']
        for name in ('original', 'replacement'):
            disk = directory / f'{name}.img'
            with disk.open('xb') as copy, image.open('rb') as source:
                shutil.copyfileobj(source, copy, 1024 * 1024)
            command.extend(['-drive', f'if=none,id={name},format=raw,file={disk}'])
        replacement = directory / 'replacement.img'
        before = digest(replacement)
        command.extend(['-device', 'usb-storage,bus=usb.0,port=1,id=mounted,drive=original,'
                                   'serial=KUROOT,bootindex=1'])
        with monitored_vm(command, output / 'mounted-root-qemu.log') as (process, qmp):
            deadline = time.monotonic() + timeout
            cursor = 0

            def expect(marker):
                nonlocal cursor
                cursor = wait_marker(serial, marker, process, deadline, cursor)

            expect('[TEST] fat32_vfs_read: PASS')
            expect('[TEST] red_flux_login_surface: PASS')
            qmp.key('ret')
            expect(HOME_FRAME)
            qmp.command('send-key', {'keys': [{'type': 'qcode', 'data': key}
                        for key in ('ctrl', 'alt', 'f7')], 'hold-time': 100})
            expect('[TEST] flux_settings_keyboard_ready: PASS')
            qmp.key('tab')
            expect('[INPUT] flux_settings_keyboard_focus: PASS')
            qmp.key('ret')
            expect('[TEST] flux_theme_persistence: PASS')
            qmp.command('device_del', {'id': 'mounted'})
            expect('device disconnected; slot retired')
            qmp.command('device_add', {'driver': 'usb-storage', 'bus': 'usb.0', 'port': '1',
                        'drive': 'replacement', 'id': 'newdisk', 'serial': 'KUROOT'})
            expect('[TEST] xhci_mass_storage_enumeration: PASS')
            qmp.key('ret')
            expect('[TEST] flux_theme_persistence: ')
            start = cursor
            expect('\n')
            if serial.read_text(errors='replace')[start:cursor].strip() != 'FAIL':
                raise RuntimeError('Settings accepted a write through the removed root volume')
        guest_log = serial.read_text(errors='replace')
        if ('[TEST] xhci_keyboard_enumeration: PASS' not in guest_log or
                '[TEST] usb_hid_keyboard_input: PASS' not in guest_log):
            raise RuntimeError('missing USB keyboard evidence on the boot storage controller')
        after = digest(replacement)
        if after != before:
            raise RuntimeError('old mount changed the contents of the replacement USB disk')
        (output / 'mounted-root-hashes.json').write_text(
            json.dumps({'before': before, 'after': after}, indent=2) + '\n')
        print('[installer-qemu] mounted USB root: stale write refused, replacement preserved: PASS',
              flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--iso', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path, help='new directory, must not exist')
    parser.add_argument('--timeout', type=int, default=240)
    parser.add_argument('--desktop-lifecycle', action='store_true',
                        help='exercise windows and Settings keyboard on first installed boot')
    parser.add_argument('--dock-order-reboot', action='store_true',
                        help='reorder Dock through a real Home key event and verify disk/reboot')
    parser.add_argument('--password-profile', action='store_true',
                        help='qualify wrong/correct passwords and a damaged profile on disposable disks')
    parser.add_argument('--readonly-only', choices=('virtio', 'usb'),
                        help='test only the read-only target fallback for the selected transport')
    parser.add_argument('--removable-targets', action='store_true',
                        help='qualify USB removal and replacement during erase confirmation')
    parser.add_argument('--mounted-usb-image', type=Path,
                        help='also exchange two disposable copies of a bootable FAT32 root image')
    args = parser.parse_args()
    if not 60 <= args.timeout <= 240:
        parser.error('timeout must be 60..240 seconds per phase')
    if args.readonly_only and (args.removable_targets or args.mounted_usb_image or
                              args.desktop_lifecycle or args.dock_order_reboot or
                              args.password_profile):
        parser.error('--readonly-only cannot be combined with other installer scenarios')
    if args.dock_order_reboot and not args.desktop_lifecycle:
        parser.error('--dock-order-reboot requires --desktop-lifecycle')
    iso = args.iso.resolve()
    if not iso.is_file():
        parser.error('ISO must be a regular file')
    if args.mounted_usb_image and (not args.removable_targets or not args.mounted_usb_image.is_file()):
        parser.error('--mounted-usb-image requires --removable-targets and a regular disk image')
    code, variables = firmware()
    output = args.output.absolute()
    output.mkdir(parents=True, exist_ok=False)
    output = output.resolve()
    if args.readonly_only:
        verify_read_only_target_recovery(
            iso, output, code, variables, args.timeout, args.readonly_only)
        return
    if args.removable_targets:
        for with_spare in (False, True):
            verify_removable_target(iso, output, code, variables, args.timeout, with_spare)
        if args.mounted_usb_image:
            verify_mounted_usb_root(args.mounted_usb_image, output, code, variables, args.timeout)
        return
    disk = output / 'installed.img'
    # Never accept an existing target or physical disk. This is the only writable
    # drive exposed to the installer, and the directory itself was just created.
    with disk.open('xb') as stream:
        stream.truncate(512 * 1024 * 1024)
    blank_hash = digest(disk)
    vars_copy = output / 'install-vars.fd'
    shutil.copyfile(variables, vars_copy)
    verify_read_only_target_recovery(
        iso, output, code, variables, args.timeout)
    serial = output / 'install-serial.log'
    command = ['qemu-system-x86_64', '-machine', 'q35,accel=tcg,i8042=off',
        '-cpu', 'max', '-smp', '4', '-m', '1024',
        '-drive', f'if=pflash,format=raw,unit=0,readonly=on,file={code}',
        '-drive', f'if=pflash,format=raw,unit=1,file={vars_copy}',
        '-drive', f'if=none,id=target,format=raw,file={disk}',
        '-device', 'ide-hd,drive=target,bus=ide.0',
        '-drive', f'if=none,id=cd,media=cdrom,readonly=on,file={iso}',
        '-device', 'ide-cd,drive=cd,bus=ide.1,bootindex=1',
        '-device', 'qemu-xhci,id=xhci', '-device', 'usb-kbd,bus=xhci.0',
        '-device', 'usb-tablet,bus=xhci.0', '-net', 'none', '-display', 'none',
        '-serial', f'file:{serial}', '-monitor', 'none',
        '-no-reboot', '-no-shutdown']
    with monitored_vm(command, output / 'install-qemu.log') as (process, qmp):
        deadline = time.monotonic() + args.timeout
        wait_marker(serial, 'installer: select setup mode:', process, deadline)
        qmp.key('down')
        qmp.key('ret')
        for marker in ('installer: select language:', 'installer: enter username:'):
            wait_marker(serial, marker, process, deadline)
            qmp.key('ret')
        wait_marker(serial, 'installer: select password mode:', process, deadline)
        if args.password_profile:
            qmp.key('down')
        qmp.key('ret')
        if args.password_profile:
            wait_marker(serial, 'installer: enter password:', process, deadline)
            for key in FIXTURE_PASSWORD:
                qmp.key(key)
            qmp.key('ret')
        wait_marker(serial, 'installer: select target disk index:', process, deadline)
        qmp.key('ret')
        wait_marker(serial, 'installer: type INSTALL to confirm:', process, deadline)
        # Exercise cancellation before granting the destructive confirmation.
        qmp.key('esc')
        wait_marker(serial, '[TEST] installer_cancel_safe: PASS', process, deadline)
        if digest(disk) != blank_hash:
            raise RuntimeError('installer wrote target before INSTALL confirmation')
        print('[installer-qemu] cancellation preserved blank disk: PASS', flush=True)
        qmp.key('ret')  # Select the same sole disposable disk again.
        time.sleep(.3)
        for key in 'install':
            qmp.key(key)
        qmp.key('ret')
        wait_marker(serial, '[TEST] installer_complete: PASS', process, deadline)
        qmp.command('screendump', {'filename': str(output / 'installed.ppm')})
        print('[installer-qemu] installation: PASS', flush=True)
    env = dict(os.environ, OVMF_CODE=code, OVMF_VARS=variables)
    expected_theme = None
    expected_text_scale = None
    expected_geometry = None
    for phase, marker in (('first-boot', 'installed_first_boot'), ('second-boot', 'installed_persistence')):
        cmd = disk_boot_command(disk, output / phase, args.timeout)
        cmd.extend([
            '--require-marker', f'[TEST] {marker}: PASS',
            '--require-marker', HOME_FRAME,
            '--require-marker', DESKTOP,
            '--screendump-after-marker', DESKTOP, str(output / (phase + '.ppm')),
        ])
        rejected_first = phase == 'first-boot'
        if args.password_profile:
            after = INSTALLED_PROFILE
            if rejected_first:
                send_keys_after(cmd, INSTALLED_PROFILE, ['n', 'o', 'ret'])
                cmd.extend(['--require-marker', BAD_PASSWORD])
                after = BAD_PASSWORD
            send_keys_after(cmd, after, [*FIXTURE_PASSWORD, 'ret'])
            cmd.extend(['--require-marker', GOOD_PASSWORD])
        else:
            cmd.extend(['--send-key-after-marker', INSTALLED_PROFILE, 'ret'])
        if args.desktop_lifecycle and phase == 'first-boot':
            cmd.extend(['--flux-lifecycle', '--flux-settings-write'])
            if args.dock_order_reboot:
                cmd.append('--flux-dock-order')
        if args.desktop_lifecycle and phase == 'second-boot':
            if expected_geometry is None:
                raise RuntimeError('missing exact Terminal geometry from first installed boot')
            cmd.extend(['--flux-lifecycle', '--flux-geometry-verify',
                        ','.join(str(value) for value in expected_geometry)])
        if expected_theme is not None:
            cmd.extend(['--require-marker', f'[SETTINGS] theme_restored={expected_theme}'])
        if expected_text_scale is not None:
            cmd.extend([
                '--require-marker',
                f'[SETTINGS] text_scale_restored={expected_text_scale}',
                '--require-marker',
                '[TEST] flux_text_scale_restore: PASS'])
            cmd.extend(['--require-marker', '[SETTINGS] wallpaper_restored=1',
                        '--require-marker', '[TEST] flux_background_restore: PASS'])
        runner_log = output / (phase + '-runner.log')
        try:
            with runner_log.open('wb') as log:
                subprocess.run(cmd, cwd=ROOT, env=env, stdout=log,
                               stderr=subprocess.STDOUT, check=True)
        except subprocess.CalledProcessError:
            # GitHub Actions otherwise only reports the wrapper command,
            # hiding the actual QMP error in an uploaded artifact.
            lines = runner_log.read_text(errors='replace').splitlines()
            print(f'[installer-qemu] {phase} QMP runner failed; last 100 lines:',
                  flush=True)
            print('\\n'.join(lines[-100:]), flush=True)
            raise
        text = (output / phase / 'serial.log').read_text(errors='replace')
        if re.search(r'PANIC_BEGIN|FATAL ERROR|\[(?:TEST|SESSION)\][^\n]*: FAIL', text):
            raise RuntimeError(phase + ' reported guest failure')
        if '[TEST] installer_package_preflight: PASS' in text or '[TEST] live_login_profile: PASS' in text:
            raise RuntimeError('booted installer/live media instead of installed disk')
        if args.password_profile:
            verify_password_login(text, rejected_first)
            print('[installer-qemu] ' + phase + ' password authentication: PASS',
                  flush=True)
        if args.dock_order_reboot and phase == 'first-boot':
            if text.count('[DOCK] order_saved_app=2 position=3') != 1:
                raise RuntimeError('guest did not reorder and save Files in Dock')
        if args.dock_order_reboot and phase == 'second-boot':
            if text.count('[DOCK] order_restored_files_position=3') != 1:
                raise RuntimeError('cold boot did not restore the exact Files Dock position')
            print('[installer-qemu] Dock order restored after cold disk reboot: PASS',
                  flush=True)
        if args.desktop_lifecycle and phase == 'first-boot':
            lifecycle = json.loads(
                (output / phase / 'lifecycle.json').read_text(encoding='utf-8'))
            closes = [
                event for event in lifecycle
                if event.get('action') == 'close' and event.get('app') == 1
            ]
            if not closes or closes[0].get('state') != 0:
                raise RuntimeError('missing normal Terminal close evidence from first boot')
            expected_geometry = tuple(
                closes[0][field] for field in ('x', 'y', 'w', 'h'))
            if not all(isinstance(value, int) and value >= 0
                       for value in expected_geometry):
                raise RuntimeError('invalid Terminal close geometry')
            expected_theme = saved_theme(text)
            expected_text_scale = saved_text_scale(text)
            if re.findall(r'^\[SETTINGS\] wallpaper_saved=(\d+)\r?$', text, re.M) != ['1']:
                raise RuntimeError('expected the wallpaper shortcut to save Graphite Grid')
        if expected_theme is not None and phase == 'second-boot':
            if '[lifecycle] Terminal geometry restored after cold disk reboot: PASS' not in runner_log.read_text(errors='replace'):
                raise RuntimeError('Terminal geometry did not survive installed cold reboot')
            print('[installer-qemu] Terminal exact geometry restored after reboot: PASS',
                  flush=True)
            restored = re.findall(r'^\[SETTINGS\] theme_restored=(\d+)\r?$', text, re.M)
            if restored != [str(expected_theme)]:
                raise RuntimeError('reboot restored a different or ambiguous theme')
            print('[installer-qemu] exact theme restored after reboot: PASS', flush=True)
            restored_scale = re.findall(
                r'^\[SETTINGS\] text_scale_restored=(\d+)\r?$', text, re.M)
            if restored_scale != [str(expected_text_scale)]:
                raise RuntimeError(
                    'reboot restored a different or ambiguous text scale')
            print('[installer-qemu] exact text scale restored after reboot: PASS',
                  flush=True)
            if re.findall(r'^\[SETTINGS\] wallpaper_restored=(\d+)\r?$', text, re.M) != ['1']:
                raise RuntimeError('reboot restored a different or ambiguous wallpaper')
            print('[installer-qemu] exact wallpaper restored after reboot: PASS', flush=True)
        print('[installer-qemu] ' + phase + ' and authenticated Home: PASS', flush=True)
    if args.password_profile:
        verify_missing_profile(disk, output, env, args.timeout)
    if args.dock_order_reboot:
        verify_dock_profile(disk, env)
    if args.desktop_lifecycle:
        image = installed_root_image(disk, env)
        listing = subprocess.check_output(['mdir', '-i', image, '::/'], text=True, env=env)
        if not re.search(r'^flx8ok\s+<DIR>', listing, re.I | re.M) or re.search(
                r'^flx8qa\s+<DIR>', listing, re.I | re.M):
            raise RuntimeError('Files mkdir/rename did not persist exactly one final directory')
        print('[installer-qemu] Files mkdir/rename persisted after reboot: PASS', flush=True)
        verify_damaged_settings(disk, output, env, args.timeout, args.password_profile)
    manifest = {'iso': str(iso), 'iso_sha256': digest(iso), 'disk_sha256': digest(disk),
                'source_sha': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip(),
                'harness_sha256': digest(Path(__file__)), 'restored_theme': expected_theme,
                'restored_text_scale': expected_text_scale,
                'restored_wallpaper': 1 if args.desktop_lifecycle else None,
                'password_profile': args.password_profile,
                'dock_order_reboot': args.dock_order_reboot,
                'damaged_settings_recovery': args.desktop_lifecycle,
                'result': 'PASS'}
    (output / 'result.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print('[installer-qemu] ISO -> new disk -> first boot -> persistent reboot: PASS', flush=True)


if __name__ == '__main__':
    main()
