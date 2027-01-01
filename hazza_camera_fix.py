#!/usr/bin/env python3
"""Hazza Camera Fix: takes the floaty feel out of Where Winds Meet's camera by adjusting your mouse movement before the game gets it.

Waits for the game, then puts ./lead between your mouse and KDE. It only acts while the game is the active window.
The toggle key (Pause by default) switches it on and off. When the game closes, or this stops, your mouse is handed straight back.
Settings: ~/.config/hazza-camera-fix.conf"""
import glob, os, select, signal, subprocess, sys, threading, time

import evdev
from evdev import ecodes as e
from gi.repository import Gio, GLib

HERE = os.path.dirname(os.path.abspath(__file__))
CONF = os.path.join(os.environ.get('XDG_CONFIG_HOME') or os.path.expanduser('~/.config'), 'hazza-camera-fix.conf')
GAME = os.environ.get('HAZZA_CAMERA_FIX_GAME', 'wwm.exe')
DEFAULTS = {'strength': 'medium', 'toggle_key': 'PAUSE', 'start_on': 'yes', 'mouse': 'auto', 'dpi': '1600'}
# camera time constant, how fast the strong and the mild lead settle, how long the push is spread over (all ms)
STRENGTH = {'gentle': (28, 14, 20, 4), 'medium': (28, 9, 16, 4), 'strong': (28, 7, 12, 3)}
SPEEDS, TUNED_AT_DPI = (.3, 3), 1800    # hand speeds (counts per ms) between which it goes from mild to strong, and the DPI they were tuned at
KWIN, SCRIPT = 'org.kde.KWin', 'hazza-camera-fix'
XML = '<node><interface name="org.hazza.CameraFix"><method name="Front"><arg type="b" direction="in"/></method><method name="Cursor"/></interface></node>'


def say(*a):
    print(time.strftime('%T'), *a, flush=True)


def settings():
    s = dict(DEFAULTS)
    if os.path.exists(CONF):
        for line in open(CONF):
            k, eq, v = line.split('#')[0].partition('=')
            if not eq:
                continue
            if k.strip().lower() in s:
                s[k.strip().lower()] = v.strip()
            else:
                say(f'{CONF}: unknown setting "{k.strip()}"')
    if s['strength'] not in STRENGTH:
        sys.exit(f'{CONF}: strength must be one of {", ".join(STRENGTH)}')
    s['key'] = e.ecodes.get('KEY_' + s['toggle_key'].upper().removeprefix('KEY_'))
    if s['key'] is None:
        sys.exit(f'{CONF}: there is no key called "{s["toggle_key"]}". Examples: PAUSE, F9, SCROLLLOCK')
    try:
        s['dpi'] = min(32000, max(100, float(s['dpi'])))
    except ValueError:
        sys.exit(f'{CONF}: dpi must be a number')
    s['start_on'] = s['start_on'].lower() in ('yes', 'true', 'on', '1')
    if s['mouse'].lower() != 'auto':
        try:
            s['id'] = tuple(int(x, 16) for x in s['mouse'].split(':'))
            assert len(s['id']) == 2
        except (ValueError, AssertionError):
            sys.exit(f'{CONF}: mouse must be auto, or the two numbers lsusb shows, like 046d:c08b')
    return s


class Desktop:
    """Talks to KDE: which window is active (front.js reports it), mouse settings, pop-ups."""
    def __init__(self):
        self.front, self.lead, self.wake = False, None, os.pipe()
        self.bus = Gio.bus_get_sync(Gio.BusType.SESSION)
        got = self.bus.call_sync('org.freedesktop.DBus', '/org/freedesktop/DBus', 'org.freedesktop.DBus', 'RequestName', GLib.Variant('(su)', ('org.hazza.CameraFix', 4)), None, 0, 5000, None)
        if got.unpack()[0] != 1:
            sys.exit('Hazza Camera Fix is already running')
        self.bus.register_object('/', Gio.DBusNodeInfo.new_for_xml(XML).interfaces[0], self.called, None, None)
        threading.Thread(target=GLib.MainLoop().run, daemon=True).start()

    def called(self, bus, sender, path, iface, method, args, reply):
        if method == 'Front':
            self.front = args.unpack()[0]
            os.write(self.wake[1], b'x')
        elif self.lead:
            try:
                os.write(self.lead.stdin.fileno(), b'cur\n')
            except OSError:
                pass
        reply.return_value(None)

    def call(self, dest, path, iface, method, args=None):
        try:
            r = self.bus.call_sync(dest, path, iface, method, args, None, 0, 5000, None).unpack()
            return r[0] if r else True
        except GLib.Error as err:
            say(f'{method}: {err.message}')

    def watch(self, on):
        self.front = False
        self.call(KWIN, '/Scripting', 'org.kde.kwin.Scripting', 'unloadScript', GLib.Variant('(s)', (SCRIPT,)))
        if on:
            self.call(KWIN, '/Scripting', 'org.kde.kwin.Scripting', 'loadScript', GLib.Variant('(ss)', (HERE + '/front.js', SCRIPT)))
            self.call(KWIN, '/Scripting', 'org.kde.kwin.Scripting', 'start')

    def copy_mouse_settings(self, old, new):
        """The desktop sees the stand-in as a new mouse, so give it the settings you chose for the real one."""
        props, iface, base = 'org.freedesktop.DBus.Properties', 'org.kde.KWin.InputDevice', '/org/kde/KWin/InputDevice/'
        for _ in range(20):         # KWin needs a moment to see the new mouse
            try:
                self.bus.call_sync(KWIN, base + new, props, 'Get', GLib.Variant('(ss)', (iface, 'name')), None, 0, 1000, None)
                break
            except GLib.Error:
                time.sleep(.03)
        mine = self.call(KWIN, base + old, props, 'GetAll', GLib.Variant('(s)', (iface,))) or {}
        for name, kind in (('pointerAccelerationProfileFlat', 'b'), ('pointerAccelerationProfileAdaptive', 'b'), ('pointerAcceleration', 'd'), ('scrollFactor', 'd'),
                           ('naturalScroll', 'b'), ('leftHanded', 'b'), ('middleEmulation', 'b')):
            if name in mine and (mine[name] or 'Profile' not in name):
                self.call(KWIN, base + new, props, 'Set', GLib.Variant('(ssv)', (iface, name, GLib.Variant(kind, mine[name]))))
        return not mine.get('pointerAccelerationProfileAdaptive')

    def note(self, text):
        """Shown like the volume pop-up, because KDE hides notifications while a full-screen game is open. Not waited for: it must never hold up the keys."""
        self.bus.call('org.kde.plasmashell', '/org/kde/osdService', 'org.kde.osdService', 'showText', GLib.Variant('(ss)', ('input-mouse', text)), None, 0, 5000, None, None)

    def warn(self, text):
        self.bus.call('org.freedesktop.Notifications', '/org/freedesktop/Notifications', 'org.freedesktop.Notifications', 'Notify', GLib.Variant(
            '(susssasa{sv}i)', ('Hazza Camera Fix', 0, 'input-mouse', text, '', [], {}, 0)), None, 0, 5000, None, None)


def game_running():
    for p in glob.glob('/proc/[0-9]*/comm'):
        try:
            if open(p).read().strip() == GAME:
                return True
        except OSError:
            pass
    return False


def devices(wanted):
    found = []
    for p in evdev.list_devices():
        try:
            d = evdev.InputDevice(p)
        except OSError:
            continue
        found.append(d) if 'hazza-camera-fix' not in d.name and wanted(d) else d.close()
    return found


def is_mouse(d, wanted_id):
    caps = d.capabilities()
    if e.REL_X not in caps.get(e.EV_REL, []) or e.BTN_LEFT not in caps.get(e.EV_KEY, []):
        return False
    if wanted_id:
        return (d.info.vendor, d.info.product) == wanted_id
    return '/devices/virtual/' not in os.path.realpath('/sys/class/input/' + os.path.basename(d.path))


def pick_mouse(s):
    """One gaming mouse often shows up as several devices, and some keyboards pretend to be a mouse too: take the one that really moves."""
    mice = devices(lambda d: is_mouse(d, s.get('id')))
    try:
        if not mice:
            say('no mouse found' + (' with that number' if 'id' in s else '') + (': can this user read /dev/input? See the README' if not evdev.list_devices() else ''))
            time.sleep(1)
        elif len(mice) == 1:
            return mice[0].path
        while mice and game_running():
            for d in select.select(mice, [], [], 2)[0]:
                try:
                    if any(x.type == e.EV_REL and x.code in (e.REL_X, e.REL_Y) for x in d.read()):
                        say('using', d.name)
                        return d.path
                except OSError:     # unplugged
                    return None
    finally:
        for d in mice:
            d.close()


def session(desk, s):
    path = pick_mouse(s)
    if not path:
        return
    lead = subprocess.Popen([HERE + '/lead', path], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
    keys = []
    try:
        node = lead.stdout.readline().split()
        if len(node) < 2:
            say('the filter did not start'); time.sleep(5); return
        flat = desk.copy_mouse_settings(os.path.basename(path), os.path.basename(node[1]))
        if lead.stdout.readline().strip() != 'ready':
            say('could not take the mouse'); time.sleep(5); return
        if not flat:
            say('pointer acceleration is on for this mouse: turn it off in System Settings')
            desk.warn('Turn off pointer acceleration for your mouse in System Settings, or this will feel wrong')
        keys = devices(lambda d: s['key'] in d.capabilities().get(e.EV_KEY, []))
        desk.lead = lead
        desk.watch(True)
        k = TUNED_AT_DPI / s['dpi']
        on = 'on ' + ' '.join(f'{x:g}' for x in (*STRENGTH[s['strength']], SPEEDS[0] / k, SPEEDS[1] / k)) + '\n'
        say(f'game found, ready. {s["toggle_key"].upper()} switches it on and off')
        active, checked = False, time.time()
        while lead.poll() is None:
            for x in select.select([desk.wake[0], *keys], [], [], 1)[0]:
                if x == desk.wake[0]:
                    os.read(x, 64)
                    continue
                try:
                    for v in x.read():
                        if v.type == e.EV_KEY and v.code == s['key'] and v.value == 1 and desk.front:
                            s['start_on'] = not s['start_on']
                            desk.note(f'Camera fix {"ON (" + s["strength"] + ")" if s["start_on"] else "OFF"}')
                except OSError:     # keyboard unplugged
                    keys.remove(x)
            if active != (s['start_on'] and desk.front):
                active = not active
                lead.stdin.write(on if active else 'off\n')
                say('camera fix', lead.stdout.readline().strip())
            if time.time() - checked > 2:
                checked = time.time()
                if not game_running():
                    break
    except (BrokenPipeError, ValueError):
        pass
    finally:
        desk.lead = None
        desk.watch(False)
        for d in keys:
            d.close()
        try:
            lead.stdin.write('quit\n')
            lead.wait(2)
        except (OSError, ValueError, subprocess.TimeoutExpired):
            lead.kill()
            lead.wait()
        say('mouse handed back')


def main():
    if len(sys.argv) > 1:
        print(__doc__)
        return
    signal.signal(signal.SIGTERM, lambda *a: sys.exit(0))
    settings()                      # complain about a bad settings file straight away
    desk = Desktop()
    say('waiting for', GAME)
    s = None
    while True:
        if game_running():
            s = s or settings()     # read once per game start; on/off survives the mouse being replugged
            session(desk, s)
        else:
            s = None
        time.sleep(2)


if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        pass
