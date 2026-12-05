#!/usr/bin/env python3
"""Exercise real Flux windows through USB input; assert guest-owned WM state."""
import argparse
import json
from pathlib import Path
import re
import socket
import time


def records(text):
    result = []
    for line in text.splitlines(keepends=True):
        if not line.endswith('\n') or not line.startswith('[WM] '):
            continue
        fields = dict(re.findall(r'(\w+)=([^\s]+)', line))
        required = {'action', 'id', 'pid', 'app', 'state', 'x', 'y', 'w', 'h',
                    'focus', 'windows', 'surfaces', 'bytes', 'sw', 'sh'}
        if not required <= fields.keys():
            raise RuntimeError(f'incomplete WM record: {line!r}')
        result.append({k: v if k == 'action' else int(v) for k, v in fields.items()})
    return result


def screenshot_region(path, x, y, w, h):
    magic, dimensions, depth, pixels = path.read_bytes().split(b'\n', 3)
    width, height = map(int, dimensions.split())
    if (magic != b'P6' or depth != b'255' or len(pixels) != width * height * 3
            or not (0 <= x < x + w <= width and 0 <= y < y + h <= height)):
        raise ValueError(f'invalid framebuffer sample: {path}, ({x}, {y})')
    return b''.join(pixels[(row * width + x) * 3:(row * width + x + w) * 3]
                    for row in range(y, y + h))


def screenshot_pixel(path, x, y):
    return screenshot_region(path, x, y, 1, 1).hex()


class Harness:
    def __init__(self, args):
        self.serial = Path(args.serial)
        self.output = Path(args.output).resolve()
        self.output.mkdir(parents=True, exist_ok=True)
        self.deadline = time.monotonic() + args.timeout
        self.results = []
        self.settings_write = getattr(args, "settings_write", False)
        self.settings_session = getattr(args, "settings_session", False)
        self.dock_order = getattr(args, "dock_order", False)
        self.geometry_verify = getattr(args, "geometry_verify", None)
        self.scale = 100
        self.connection = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.connection.settimeout(3)
        self.connection.connect(args.qmp)
        self.stream = self.connection.makefile('rwb', buffering=0)
        if 'QMP' not in json.loads(self.stream.readline()):
            raise RuntimeError('missing QMP greeting')
        self.execute('qmp_capabilities')

    def execute(self, command, arguments=None):
        self.stream.write((json.dumps({'execute': command, 'arguments': arguments or {}}) + '\n').encode())
        while True:
            line = self.stream.readline()
            if not line:
                raise RuntimeError('QMP disconnected')
            message = json.loads(line)
            if 'error' in message:
                raise RuntimeError(message['error'])
            if 'return' in message:
                return message['return']

    def read(self):
        text = self.serial.read_text(errors='replace')
        if re.search(r'PANIC_BEGIN|FATAL ERROR|\[(?:TEST|SESSION|INPUT)\][^\n]*: FAIL', text):
            raise RuntimeError('guest reported a failure; inspect serial.log')
        return records(text)

    def wait_marker(self, marker, previous=0):
        deadline = min(self.deadline, time.monotonic() + 30)
        while time.monotonic() < deadline:
            self.read()
            if self.serial.read_text(errors='replace').count(marker) > previous:
                return
            time.sleep(.1)
        raise TimeoutError('no fresh marker: ' + marker)

    def mark(self):
        return len(self.read())

    def wait(self, start, action, app=1, window=None):
        deadline = min(self.deadline, time.monotonic() + 30)
        while time.monotonic() < deadline:
            for event in self.read()[start:]:
                if (event['action'] == action and event['app'] == app
                        and (window is None or event['id'] == window)):
                    self.results.append(event)
                    print('[lifecycle] ' + json.dumps(event), flush=True)
                    return event
            time.sleep(.1)
        raise TimeoutError(f'no fresh {action} for app={app}, window={window}')

    def key(self, *keys):
        self.execute('send-key', {'keys': [{'type': 'qcode', 'data': key} for key in keys], 'hold-time': 100})
        time.sleep(.2)

    def input_events(self, events, display=None):
        arguments = {'events': events}
        if display is not None:
            arguments.update(device=display, head=0)
        self.execute('input-send-event', arguments)

    def run_split_keyboards(self):
        def keys(display, down, *names):
            events = [{'type': 'key', 'data': {
                'down': down, 'key': {'type': 'qcode', 'data': name}}} for name in names]
            self.input_events(events, display)
            time.sleep(.2)

        def tap(display, name):
            keys(display, True, name)
            keys(display, False, name)

        self.wait_marker('installer: select setup mode:')
        tap('screen1', 'ret')
        self.wait_marker('[TEST] live_login_profile: PASS')
        tap('screen2', 'ret')
        self.wait_marker('[SESSION] flux_home_first_frame: PASS')
        for modifiers, trigger, function, app, marker in (
                ('screen1', 'screen2', 'f7', 6, '[TEST] flux_settings_keyboard_ready: PASS'),
                ('screen2', 'screen1', 'f3', 2, '[TEST] flux_files_readdir: PASS')):
            start = self.mark()
            previous = self.serial.read_text(errors='replace').count(marker)
            keys(modifiers, True, 'ctrl', 'alt')
            try:
                tap(trigger, function)
                self.wait(start, 'present', app=app)
                self.wait_marker(marker, previous)
            finally:
                keys(modifiers, False, 'alt', 'ctrl')
        (self.output / 'keyboard-chords.json').write_text(json.dumps(self.results, indent=2) + '\n')

    def pointer(self, info, x, y, display=None):
        # The guest floors tablet samples. Round the encoded value upwards
        # so a test that targets a one-pixel edge hits that exact pixel.
        dx, dy = info['sw'] - 1, info['sh'] - 1
        assert 0 <= x <= dx and 0 <= y <= dy
        self.input_events([
            {'type': 'abs', 'data': {'axis': 'x', 'value': (x * 32767 + dx - 1) // dx}},
            {'type': 'abs', 'data': {'axis': 'y', 'value': (y * 32767 + dy - 1) // dy}}], display)
        time.sleep(.15)

    def button(self, down, display=None):
        self.input_events([{'type': 'btn', 'data': {'button': 'left', 'down': down}}], display)
        time.sleep(.15)

    def run_split_pointers(self):
        self.wait_marker('installer: select setup mode:')
        self.key('ret')
        self.wait_marker('[TEST] live_login_profile: PASS')
        self.key('ret')
        self.wait_marker('[SESSION] flux_home_first_frame: PASS')
        start = self.mark()
        self.key('ctrl', 'alt', 'f2')
        window = self.wait(start, 'present', app=1)
        for unplug in (False, True):
            x = window['x'] + window['w'] // 2
            y = window['y'] + 12
            for display in ('screen2', 'screen1'):
                self.pointer(window, x, y, display)
            self.button(True, 'screen1')
            start = self.mark()
            if unplug:
                # Both tablets hold Left. Removing the first must keep the grab.
                self.button(True, 'screen2')
                self.execute('device_del', {'id': 'kurogane_usb_tablet'})
                self.wait_marker('HID device disconnected; slot retired')
            self.pointer(window, x + 70, y + 55, 'screen2')
            self.button(False, 'screen2' if unplug else 'screen1')
            moved = self.wait(start, 'move', app=1, window=window['id'])
            if (moved['x'], moved['y']) != (window['x'] + 70, window['y'] + 55):
                raise RuntimeError(f'Terminal drag lost across USB pointers: {window} -> {moved}')
            window = moved
        (self.output / 'pointer-drags.json').write_text(json.dumps(self.results, indent=2) + '\n')

    def scroll_down(self, info, x, y, steps):
        self.pointer(info, x, y)
        for _ in range(steps):
            self.execute('input-send-event', {'events': [
                {'type': 'btn', 'data': {'button': 'wheel-down', 'down': down}}
                for down in (True, False)]})
            time.sleep(.07)

    def pixels(self, logical):
        return (logical * self.scale + 99) // 100

    def header_height(self, info):
        return min(self.pixels(36), max(
            self.pixels(20), info['h'] - self.pixels(4) - self.pixels(52)))

    def control(self, info, index, last_pixel=False):
        width, height = self.pixels(22), self.pixels(20)
        x = info['x'] + info['w'] - self.pixels(8) - width - index * (width + self.pixels(4))
        y = info['y'] + (self.header_height(info) - height) // 2
        self.pointer(info, x + (width - 1 if last_pixel else width // 2),
                     y + (height - 1 if last_pixel else height // 2))
        self.button(True)
        self.button(False)

    def screenshot(self, name):
        target = self.output / (name + '.ppm')
        if target.exists():
            raise FileExistsError(target)
        time.sleep(.3)
        self.execute('screendump', {'filename': str(target)})

    def open_settings(self):
        marker = '[TEST] flux_settings_keyboard_ready: PASS'
        previous = self.serial.read_text(errors='replace').count(marker)
        start = self.mark()
        self.key('ctrl', 'alt', 'f7')
        settings = self.wait(start, 'present', app=6)
        self.wait_marker(marker, previous)
        return settings

    def verify_wallpaper_shortcut(self, session_only):
        settings = self.open_settings()
        if session_only:
            self.screenshot('wallpaper-before')
        # Settings reveals Previous Color on open. Two metrics, a button,
        # a label and the selected button consume 250 logical pixels.
        # At 200% the taller chrome leaves room for one metric above the
        # shortcut. Click it in the initial viewport, without scrolling.
        header = self.header_height(settings)
        viewport = settings['h'] - header - self.pixels(4)
        metrics = 2 if viewport >= self.pixels(250) else 1
        y = settings['y'] + header + self.pixels(16 + metrics * 66 + 17)
        for wallpaper in ((1, 2, 0) if session_only else (1,)):
            self.pointer(settings, settings['x'] + 100, y)
            self.button(True)
            self.button(False)
            mode = 'session' if session_only else 'saved'
            self.wait_marker(f'[SETTINGS] wallpaper_{mode}={wallpaper}')
            if session_only:
                self.screenshot(f'wallpaper-{wallpaper}')
        if session_only:
            # Read only exposed desktop pixels to the right of Home and Settings.
            samples = [screenshot_region(self.output / (name + '.ppm'),
                        settings['sw'] - 90, 245, 60, 72)
                       for name in ('wallpaper-before', 'wallpaper-1',
                                    'wallpaper-2', 'wallpaper-0')]
            assert len(set(samples[:3])) == 3, 'desktop did not show three distinct wallpapers'
            assert samples[0] == samples[3], 'wallpaper did not cycle back to Forged Steel'
        start = self.mark()
        self.control(settings, 0)
        self.wait(start, 'close', app=6, window=settings['id'])

    def verify_profile_reset(self):
        start = self.mark()
        self.key('ctrl', 'alt', 'f2')
        terminal = self.wait(start, 'present', app=1)
        start = self.mark()
        self.control(terminal, 1)
        maximized = self.wait(start, 'maximize', window=terminal['id'])
        settings = self.open_settings()
        # Shift+Tab from Previous Color reaches Next Wallpaper. A second
        # Shift+Tab from there wraps to Reset Interface Profile.
        self.key('shift', 'tab')
        self.key('ret')
        self.wait_marker('[SETTINGS] wallpaper_session=1', 1)
        for _ in range(8):
            self.key('tab')
        start = self.mark()
        self.key('ret')
        self.wait_marker('[SETTINGS] style_session')
        classic = self.wait(start, 'workspace', window=maximized['id'])
        assert classic['state'] == 2 and classic['x'] < maximized['x']
        assert classic['w'] > maximized['w'] and classic['h'] > maximized['h']
        start = self.mark()
        self.control(classic, 0)
        self.wait(start, 'close', window=classic['id'])
        print('[lifecycle] Classic switch reflows a maximized Terminal: PASS', flush=True)
        self.key('tab')
        self.key('ret')
        self.wait_marker('[SETTINGS] contrast_session')
        self.screenshot('profile-before-reset')
        for _ in range(10):
            self.key('shift', 'tab')
        self.key('ret')
        self.wait_marker('[TEST] flux_settings_profile_reset: PASS')
        self.scale = 100
        self.screenshot('profile-after-reset')
        initial, changed, reset = (
            self.output / (name + '.ppm') for name in
            ('06-settings-before-color', 'profile-before-reset', 'profile-after-reset'))
        assert screenshot_pixel(reset, 42, 92) == screenshot_pixel(initial, 42, 92) == '8b1824'
        # The Modern identity header is restored at its original scale.
        assert screenshot_region(reset, 78, 8, 380, 44) == screenshot_region(initial, 78, 8, 380, 44)
        # Settings returns to the first panel so the reset result below it is visible.
        panel = (settings['x'] + 24, settings['y'] + 60, 300, 22)
        assert screenshot_region(reset, *panel) == screenshot_region(initial, *panel)
        # This band on the right is desktop-only, beyond the application windows.
        desktop = (settings['sw'] - 90, 245, 60, 72)
        assert screenshot_region(reset, *desktop) == screenshot_region(initial, *desktop)
        assert screenshot_region(changed, *desktop) != screenshot_region(reset, *desktop)
        print('[lifecycle] PASS: profile reset restored the default desktop rendering', flush=True)

    def verify_scaled_files_edge(self, files):
        start = self.mark()
        self.key('ctrl', 'alt', 'f3')
        files = self.wait(start, 'focus', app=2, window=files['id'])
        # Files starts in /, sorts directories first, and its first tile
        # follows the panel and breadcrumb. Click the *last painted pixel*
        # of the tile at 200%, not its center. Previously inverse rounding
        # sent that pixel to the first logical row below the tile.
        tile_x = 16 + 12
        tile_bottom = 16 + (38 + 6) + (22 + 6) + 68
        x = files['x'] + self.pixels(4 + tile_x + 40)
        y = files['y'] + self.pixels(36 + tile_bottom) - 1
        assert x < files['x'] + files['w'] - self.pixels(4)
        assert y < files['y'] + files['h'] - self.pixels(4)
        self.pointer(files, x, y)
        self.button(True)
        self.button(False)
        self.screenshot('08-files-200-percent')
        # History can go back only if the pointer really opened a folder.
        marker = '[TEST] flux_files_history: PASS'
        previous = self.serial.read_text(errors='replace').count(marker)
        self.key('alt', 'left')
        self.wait_marker(marker, previous)
        print('[lifecycle] Files tile edge at 200% opened a real directory: PASS',
              flush=True)

        # At this logical width there is one column. The next directory
        # moved under the first, so click the new row and verify its slot.
        wrapped = '[FILES] opened_tile=1'
        previous_tile = self.serial.read_text(errors='replace').count(wrapped)
        self.pointer(files, x, y + 2 * (68 + 8))
        self.button(True)
        self.button(False)
        self.wait_marker(wrapped, previous_tile)
        self.key('alt', 'left')
        self.wait_marker(marker, previous + 1)
        print('[lifecycle] Files wrapped directory tile at 200%: PASS', flush=True)

        # Scroll at the left margin, outside the directory tiles. The last
        # page ends with the two mutation buttons followed by a status label.
        button_rows = ((files['h'] - self.pixels(40)) // 2 - 16 - 22) // 40
        assert 2 <= button_rows <= 8

        def click_mutation(rows_from_end):
            previous_scrolls = self.serial.read_text(errors='replace').count(
                '[TEST] flux_files_controls_scroll: PASS')
            self.scroll_down(files, files['x'] + 12, files['y'] + self.pixels(36) + 54, 16)
            self.wait_marker('[TEST] flux_files_controls_scroll: PASS', previous_scrolls)
            row_y = 16 + (button_rows - rows_from_end) * 40 + 17
            self.pointer(files, files['x'] + 100, files['y'] + self.pixels(36 + row_y))
            self.button(True)
            self.button(False)

        click_mutation(2)
        for key in 'flx8qa':
            self.key(key)
        self.key('ret')
        self.wait_marker('[TEST] flux_files_mkdir: PASS')
        for key in 'flx8qa':
            self.key(key)
        self.pointer(files, x, files['y'] + self.pixels(36 + tile_bottom - 30))
        for down in (True, False):
            self.execute('input-send-event', {'events': [
                {'type': 'btn', 'data': {'button': 'right', 'down': down}}]})
            time.sleep(.15)
        click_mutation(1)
        for _ in range(6):
            self.key('backspace')
        for key in 'flx8ok':
            self.key(key)
        self.key('ret')
        self.wait_marker('[TEST] flux_files_rename: PASS')
        self.screenshot('09-files-rename-200-percent')
        print('[lifecycle] Files created and renamed a directory at 200%: PASS', flush=True)

    def run(self):
        if self.geometry_verify is not None:
            # On the cold installed-disk boot, launch Terminal with real USB
            # key input and check the exact previously persisted WM geometry.
            time.sleep(2)
            start = self.mark()
            self.key('ctrl', 'alt', 'f2')
            actual = self.wait(start, 'present', app=1)
            expected = dict(zip(('x', 'y', 'w', 'h'), self.geometry_verify))
            if any(actual[k] != value for k, value in expected.items()):
                raise RuntimeError(
                    f'Terminal geometry after cold reboot differs: '
                    f'expected={expected}, actual={actual}')
            self.read()
            print('[lifecycle] Terminal geometry restored after cold disk reboot: PASS',
                  flush=True)
            return
        time.sleep(2)  # Let Home's normal autostart finish before resource checks.
        start = self.mark()
        self.key('ctrl', 'alt', 'f2')
        terminal = self.wait(start, 'present')
        ident = terminal['id']
        assert terminal['pid'] > 0 and terminal['state'] == 0
        self.screenshot('01-terminal')

        start = self.mark()
        self.control(terminal, 2)
        minimized = self.wait(start, 'minimize', window=ident)
        assert minimized['state'] == 1 and minimized['focus'] != ident
        start = self.mark()
        self.key('ctrl', 'alt', 'f2')
        restored = self.wait(start, 'restore', window=ident)
        assert restored['state'] == 0 and restored['focus'] == ident
        assert all(restored[k] == terminal[k] for k in ('x', 'y', 'w', 'h', 'pid'))

        start = self.mark()
        self.control(restored, 1)
        maximized = self.wait(start, 'maximize', window=ident)
        assert maximized['state'] == 2 and maximized['w'] > terminal['w']
        self.screenshot('02-maximized')
        start = self.mark()
        self.control(maximized, 2)
        assert self.wait(start, 'minimize', window=ident)['state'] == 1
        start = self.mark()
        self.key('ctrl', 'alt', 'f2')
        maximized = self.wait(start, 'restore', window=ident)
        assert maximized['state'] == 2
        start = self.mark()
        self.control(maximized, 1)
        restored = self.wait(start, 'restore', window=ident)
        assert restored['state'] == 0
        assert all(restored[k] == terminal[k] for k in ('x', 'y', 'w', 'h'))

        start = self.mark()
        x, y = restored['x'] + 100, restored['y'] + 18
        self.pointer(restored, x, y)
        self.button(True)
        self.pointer(restored, x + 50, y + 40)
        self.button(False)
        moved = self.wait(start, 'move', window=ident)
        assert moved['x'] > restored['x'] and moved['y'] > restored['y']
        start = self.mark()
        x, y = moved['x'] + moved['w'] - 5, moved['y'] + moved['h'] - 5
        self.pointer(moved, x, y)
        self.button(True)
        self.pointer(moved, x + 35, y + 25)
        self.button(False)
        resized = self.wait(start, 'resize', window=ident)
        assert resized['w'] > moved['w'] and resized['h'] > moved['h']
        if self.settings_write:
            # Await an actual Settings Service SET, not merely the compositor
            # notification: only the expected exact geometry qualifies.
            marker = ('[WINDOW] geometry_saved key=window.terminal '
                      f"x={resized['x']} y={resized['y']} "
                      f"w={resized['w']} h={resized['h']}")
            self.wait_marker(marker)
            print('[lifecycle] Terminal exact geometry persisted: PASS',
                  flush=True)
        self.screenshot('03-resized')

        start = self.mark()
        self.key('ctrl', 'alt', 'f3')
        files = self.wait(start, 'present', app=2)
        assert files['focus'] == files['id'] and files['pid'] != terminal['pid']
        start = self.mark()
        self.key('ctrl', 'alt', 'f2')
        assert self.wait(start, 'focus', window=ident)['focus'] == ident
        final_bounds = resized
        if self.settings_write:
            # Move once more after the first save, then close without
            # waiting for the periodic geometry write.
            start = self.mark()
            x, y = resized['x'] + 100, resized['y'] + 18
            self.pointer(resized, x, y)
            self.button(True)
            self.pointer(resized, x - 30, y - 25)
            self.button(False)
            final_bounds = self.wait(start, 'move', window=ident)
            assert final_bounds['x'] < resized['x'] and final_bounds['y'] < resized['y']
        start = self.mark()
        self.control(final_bounds, 0)
        closed = self.wait(start, 'close', window=ident)
        assert closed['focus'] != ident
        assert closed['windows'] == files['windows'] - 1
        assert closed['surfaces'] == files['surfaces'] - 1
        assert closed['bytes'] < files['bytes']
        time.sleep(1)
        start = self.mark()
        self.key('ctrl', 'alt', 'f2')
        reopened = self.wait(start, 'present')
        assert reopened['id'] != ident and reopened['pid'] != terminal['pid']
        assert reopened['windows'] == files['windows']
        if self.settings_write:
            assert all(reopened[k] == final_bounds[k] for k in ('x', 'y', 'w', 'h')), (
                'Terminal did not restore the exact Settings profile on reopen',
                reopened, final_bounds)
            print('[lifecycle] Terminal geometry restored on reopen: PASS',
                  flush=True)
        self.screenshot('04-reopened')
        for cycle in range(3):
            start = self.mark()
            self.control(reopened, 0)
            closed = self.wait(start, 'close', window=reopened['id'])
            assert closed['windows'] == files['windows'] - 1
            assert closed['surfaces'] == files['surfaces'] - 1
            assert closed['bytes'] < files['bytes']
            # Compare the actual release baseline, without assuming payload size.
            if cycle == 0:
                released_bytes = closed['bytes']
            else:
                assert closed['bytes'] == released_bytes
            previous = reopened
            time.sleep(1)
            start = self.mark()
            self.key('ctrl', 'alt', 'f2')
            reopened = self.wait(start, 'present')
            assert reopened['pid'] != previous['pid'] and reopened['id'] != previous['id']
            assert all(reopened[k] == files[k] for k in ('windows', 'surfaces', 'bytes'))
        self.screenshot('05-churn-complete')
        start = self.mark()
        self.key('ctrl', 'alt', 'f7')
        settings = self.wait(start, 'present', app=6)
        self.wait_marker('[TEST] flux_settings_keyboard_ready: PASS')
        if self.settings_session:
            self.screenshot('06-settings-before-color')
            # Default scale. Content starts after 36px of chrome. The next
            # color button is centered 283px down the initial form.
            self.pointer(settings, settings['x'] + 100, settings['y'] + 36 + 283)
            self.button(True)
            self.button(False)
            self.wait_marker('[SETTINGS] theme_session=1')
            self.screenshot('07-settings-after-color')
            for window in (files, reopened, settings):
                # Sample inside content, left of the first layout column.
                x, y = window['x'] + 6, window['y'] + 46
                assert screenshot_pixel(self.output / '06-settings-before-color.ppm', x, y) == '090a0c'
                assert screenshot_pixel(self.output / '07-settings-after-color.ppm', x, y) == '0d0a16', window
            assert screenshot_pixel(self.output / '06-settings-before-color.ppm', 42, 92) == '8b1824'
            assert screenshot_pixel(self.output / '07-settings-after-color.ppm', 42, 92) == '6c46a1'
            self.pointer(settings, settings['x'] + 100, settings['y'] + 36 + 243)
            self.button(True)
            self.button(False)
            self.wait_marker('[SETTINGS] theme_session=0')
            self.screenshot('settings-after-previous-color')
            for window in (files, reopened, settings):
                x, y = window['x'] + 6, window['y'] + 46
                assert screenshot_pixel(self.output / 'settings-after-previous-color.ppm', x, y) == '090a0c'
            assert screenshot_pixel(self.output / 'settings-after-previous-color.ppm', 42, 92) == '8b1824'
            self.pointer(settings, settings['x'] + 100, settings['y'] + 36 + 283)
            self.button(True)
            self.button(False)
            self.wait_marker('[SETTINGS] theme_session=1', 1)
            # Select the next keyboard control from NEXT COLOR and apply
            # the preceding size (100% wraps to 200%).
            self.key('tab')
            self.key('ret')
            self.wait_marker('[SETTINGS] text_scale_session=200')
            self.key('ret')
            self.wait_marker('[SETTINGS] text_scale_session=150')
            self.key('tab')
            self.key('ret')
            self.wait_marker('[SETTINGS] text_scale_session=200', 1)
            self.key('ret')
            self.wait_marker('[SETTINGS] text_scale_session=100')
            self.key('ret')
            self.wait_marker('[SETTINGS] text_scale_session=125')
            self.key('ret')
            self.wait_marker('[SETTINGS] text_scale_session=150', 1)
            self.key('ret')
            self.wait_marker('[SETTINGS] text_scale_session=200', 2)
            self.scale = 200
            assert '[SETTINGS] theme_saved=' not in self.serial.read_text(errors='replace')
            start = self.mark()
            self.control(settings, 0, last_pixel=True)
            self.wait(start, 'close', app=6, window=settings['id'])
            # Reveal the Home scene after the change. It was already open
            # before Settings, as were Files and Terminal.
            for app in (reopened, files):
                start = self.mark()
                self.control(app, 0)
                self.wait(start, 'close', app=app['app'], window=app['id'])
            home = next(r for r in self.read() if r['action'] == 'present' and r['app'] == 0)
            self.screenshot('08-home-after-color')
            assert screenshot_pixel(self.output / '08-home-after-color.ppm',
                                    home['x'] + 12, home['y'] + 24) == '0d0a16'
            self.verify_wallpaper_shortcut(session_only=True)
            for char in 'notifications':
                self.key(char)
            start = self.mark()
            self.key('ret')
            notifications = self.wait(start, 'present', app=8)
            self.wait_marker('[TEST] flux_notification_center_public_record: PASS')
            # Refresh sits before the notices so it remains reachable at 200%.
            self.pointer(notifications, notifications['x'] + 70,
                         notifications['y'] + self.pixels(36 + 16 + 44 + 28 + 17))
            self.button(True)
            self.button(False)
            self.wait_marker('[NOTIFY] refreshed=')
            assert re.search(r'\[NOTIFY\] refreshed=[1-3]\b',
                             self.serial.read_text(errors='replace'))
            start = self.mark()
            self.control(notifications, 0)
            self.wait(start, 'close', app=8, window=notifications['id'])
            self.key('esc')
            for char in 'monitor':
                self.key(char)
            start = self.mark()
            self.key('ret')
            monitor = self.wait(start, 'present', app=5)
            self.wait_marker('[TEST] flux_sysmon_snapshot: PASS')
            self.screenshot('09-monitor-uptime')
            time.sleep(1.2)
            self.screenshot('10-monitor-uptime')
            x = monitor['x'] + self.pixels(4 + 16)
            y = monitor['y'] + self.pixels(36 + 16 + 44) + 6
            assert screenshot_region(self.output / '09-monitor-uptime.ppm', x, y, 250, 20) != \
                screenshot_region(self.output / '10-monitor-uptime.ppm', x, y, 250, 20)
            start = self.mark()
            self.control(monitor, 0)
            self.wait(start, 'close', app=5, window=monitor['id'])
            self.key('esc')
            for char in 'files':
                self.key(char)
            start = self.mark()
            self.key('ret')
            found = self.wait(start, 'present', app=2)
            start = self.mark()
            self.control(found, 0)
            self.wait(start, 'close', app=2, window=found['id'])
            # The larger Modern rail still routes the new last row pixel
            # to Files, even where the 100% rail would choose Settings.
            row = min(self.pixels(72), (home['sh'] - 66 - 58 - 66 - 6) // 6)
            assert row > 72
            start = self.mark()
            self.pointer(home, 42, 66 + 6 + 2 * row - 1)
            self.button(True)
            self.button(False)
            found = self.wait(start, 'present', app=2)
            print('[lifecycle] 200% Modern rail edge opens Files: PASS', flush=True)
            start = self.mark()
            self.control(found, 0)
            self.wait(start, 'close', app=2, window=found['id'])
            self.scroll_down(home, home['x'] + 65, home['y'] + 70, 16)
            self.wait_marker('[TEST] flux_home_wheel_navigation: PASS')
            # With the Files search filter, the final page has one tile row
            # followed by Pin/Unpin and Log out at the default Home bounds.
            self.pointer(home, home['x'] + 100, home['y'] + 8 + 2 * (16 + 76 + 40 + 17))
            self.button(True)
            self.button(False)
            self.wait_marker('[TEST] desktop_logout_requested: PASS')
            self.wait_marker('[TEST] red_flux_login_surface: PASS', 1)
            self.key('ret')
            self.wait_marker('[SESSION] flux_home_first_frame: PASS', 1)
            self.wait_marker('[SETTINGS] text_scale_restored=200')
            self.verify_profile_reset()
            (self.output / 'lifecycle.json').write_text(json.dumps(self.results, indent=2) + '\n')
            print('[lifecycle] PASS: live color and scale applied through Settings IPC', flush=True)
            return
        self.key('tab')
        self.wait_marker('[INPUT] flux_settings_keyboard_focus: PASS')
        if self.settings_write:
            self.key('ret')
            self.wait_marker('[TEST] flux_theme_persistence: PASS')
            self.key('tab')
            self.wait_marker('[INPUT] flux_settings_keyboard_focus: PASS', 1)
            # TEXT SIZE - wraps 100% to 200%, where a last-pixel hit
            # exercises the most visible edge error.
            self.key('ret')
            self.wait_marker('[TEST] flux_text_scale_persistence: PASS')
            self.wait_marker('[SETTINGS] text_scale_saved=200')
            self.scale = 200
            start = self.mark()
            x = settings['x'] + settings['w'] - 5
            y = settings['y'] + settings['h'] - 5
            previous_height = settings['h']
            self.pointer(settings, x, y)
            self.button(True)
            self.pointer(settings, x, y - 150)
            self.button(False)
            settings = self.wait(start, 'resize', app=6, window=settings['id'])
            assert settings['h'] < previous_height
            self.key('shift', 'tab')
            self.wait_marker('[INPUT] flux_settings_keyboard_focus: PASS', 2)
        # Return to the color controls after exercising text-scale persistence.
        self.key('shift', 'tab')
        self.wait_marker(
            '[INPUT] flux_settings_keyboard_focus: PASS',
            3 if self.settings_write else 1)
        self.screenshot('06-settings-keyboard-scroll')
        self.key('tab')
        self.wait_marker(
            '[INPUT] flux_settings_keyboard_focus: PASS',
            4 if self.settings_write else 2)
        self.screenshot('07-settings-keyboard-wrap')
        if self.settings_write:
            self.key('spc')
            self.wait_marker('[TEST] flux_theme_persistence: PASS', 1)
        start = self.mark()
        self.control(settings, 0)
        self.wait(start, 'close', app=6, window=settings['id'])
        if self.settings_write:
            self.verify_wallpaper_shortcut(session_only=False)
            self.verify_scaled_files_edge(files)
            start = self.mark()
            self.key('ctrl', 'alt', 'f2')
            terminal = self.wait(start, 'focus', window=reopened['id'])
            output_samples = []
            for index, command in enumerate(('ls', 'echo', 'echo j', 'echo k')):
                for char in command:
                    self.key('spc' if char == ' ' else char)
                if command == 'ls':
                    self.screenshot('10-terminal-input-200-percent')
                    # The selected input border is Crimson after the installed
                    # Settings sequence, and fits below three output rows.
                    x = terminal['x'] + self.pixels(4 + 16) + 24
                    y = terminal['y'] + self.pixels(36 + 16 + 44 + 3 * 28)
                    assert screenshot_pixel(self.output / '10-terminal-input-200-percent.ppm',
                                            x, y) == 'bd2849'
                self.key('ret')
                if command == 'ls':
                    self.screenshot('11-terminal-ls-200-percent')
                else:
                    name = f'terminal-echo-{index}'
                    self.screenshot(name)
                    x = terminal['x'] + self.pixels(4 + 16)
                    y = terminal['y'] + self.pixels(36 + 16 + 44 + 2 * 28) + 6
                    output_samples.append(screenshot_region(
                        self.output / (name + '.ppm'), x, y, 30, 20))
            assert len(set(output_samples)) == 3, 'empty echo, j and k must have distinct output'
            if self.dock_order:
                # Close every other app before controlling the real Home
                # keyboard focus. Home's initial selection is Terminal (0),
                # so DOWN selects Files (app=2), then SHIFT+RIGHT moves it
                # from Dock position 2 to position 3 through the real UI.
                for app in (terminal, files):
                    start = self.mark()
                    self.control(app, 0)
                    self.wait(start, 'close', app=app['app'], window=app['id'])
                # Dock focus shortcuts do not guarantee a selected Home tile.
                # Search exactly for Files to select app 2 independently of
                # whichever application shortcut was used last.
                self.key('esc')
                for char in 'files':
                    self.key(char)
                marker = '[DOCK] order_saved_app=2 position=3'
                previous = self.serial.read_text(errors='replace').count(marker)
                self.key('shift', 'right')
                try:
                    self.wait_marker(marker, previous)
                except TimeoutError as error:
                    # Show only relevant public Dock state, not passwords or
                    # unrelated guest serial data, when this step regresses.
                    dock_events = [
                        line for line in self.serial.read_text(errors='replace').splitlines()
                        if line.startswith('[DOCK] ')
                    ]
                    raise RuntimeError(
                        f'Dock reorder not saved; recent events: {dock_events[-20:]!r}'
                    ) from error
                self.screenshot('dock-order-reordered')
                print('[lifecycle] Flux Dock reorder saved through guest keyboard: PASS',
                      flush=True)
        (self.output / 'lifecycle.json').write_text(json.dumps(self.results, indent=2) + '\n')
        self.read()  # Fail even if a fault follows the last accepted transition.
        print('[lifecycle] PASS: minimize/restore/maximize/move/resize/focus/close/reopen/settings-keyboard', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ('qmp', 'serial', 'output'):
        parser.add_argument('--' + field, required=True)
    parser.add_argument('--timeout', type=float, default=180)
    split = parser.add_mutually_exclusive_group()
    split.add_argument('--split-keyboards', action='store_true',
                       help='route shortcuts across two display-bound USB keyboards')
    split.add_argument('--split-pointers', action='store_true',
                       help='drag a window across USB pointers and unplug a button owner')
    parser.add_argument('--settings-write', action='store_true',
                        help='also activate and save themes; requires writable root')
    parser.add_argument('--settings-session', action='store_true',
                        help='click a color and exercise temporary UI scale on a Live ISO')
    parser.add_argument('--dock-order', action='store_true',
                        help='reorder the real Home Dock and save its profile on installed media')
    parser.add_argument('--geometry-verify',
                        help='only verify Terminal x,y,w,h after installed cold reboot')
    args = parser.parse_args()
    if args.timeout <= 0:
        parser.error('timeout must be positive')
    if args.settings_write and args.settings_session:
        parser.error('settings storage modes are mutually exclusive')
    if args.dock_order and not args.settings_write:
        parser.error('Dock order verification requires --settings-write')
    if args.geometry_verify is not None:
        if args.settings_write or args.settings_session or args.dock_order:
            parser.error('geometry reboot check cannot modify settings')
        parts = args.geometry_verify.split(',')
        if len(parts) != 4 or not all(part.isdecimal() for part in parts):
            parser.error('--geometry-verify must be x,y,w,h decimal integers')
        args.geometry_verify = tuple(int(part) for part in parts)
        x, y, w, h = args.geometry_verify
        if not (0 <= x <= 16384 and 0 <= y <= 16384 and
                260 <= w <= 16384 and 160 <= h <= 16384):
            parser.error('invalid window geometry for reboot verification')
    harness = Harness(args)
    try:
        if args.split_keyboards:
            harness.run_split_keyboards()
        elif args.split_pointers:
            harness.run_split_pointers()
        else:
            harness.run()
    finally:
        harness.stream.close()
        harness.connection.close()


if __name__ == '__main__':
    main()
