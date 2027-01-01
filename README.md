# Hazza Lead

**Takes the floaty feel out of the camera in Where Winds Meet. For Linux with KDE Plasma, and an early version for Windows 10 and 11.**

The game puts your camera on a spring, so it trails behind your hand. On a quick flick, the spring adds about 130 ms before the camera settles. With Hazza Lead it adds about 26 ms.

I measured that by filming the game with the same recorded mouse movement played back with and without the fix. It's one PC and one mouse, so your numbers may differ a bit.

## Read this first

- **It could get you banned.** It doesn't touch the game's files or memory: it only changes your mouse movement before the game gets it. But I don't know what the game's anti-cheat thinks of that, and nobody has promised it's allowed. Use it at your own risk.
- **On Windows, the game can tell a program is moving your mouse.** Windows marks those movements, and Hazza Lead doesn't hide that.
- **On Linux, it needs access to your mouse and keyboard.** The installer adds you to Linux's `input` group so it can read the mouse and the on/off key. Every program you run can then do the same, not just this one.

## Windows

> **Early version.** It works in the real game, but I could only test that on Linux (through Wine), not on real Windows yet. There the camera settled about 54 ms after the hand instead of 165 ms, and 65 ms when I copied how Windows 11 slows down mouse data. Tell me how it goes.

There's nothing to install and no driver.

1. Put `hazza-lead.exe` in a folder of its own and start it. Windows asks for administrator rights, because the game runs as administrator too.
2. Right-click its icon by the clock and pick your **mouse DPI**.
3. In Windows' mouse settings, turn **Enhance pointer precision off**.
4. Start the game.

Windows may warn you that it doesn't know this program. It's new and not signed. If you'd rather not trust my file, build it yourself with [`windows/build.sh`](windows/build.sh).

Press **Pause** in game to switch it on or off. It rests whenever the cursor is showing, so your mouse is normal in menus. To get rid of it, quit it and delete the folder.

If it doesn't work, open an issue and add the `hazza-lead.log` file from that folder.

## Linux

You need KDE Plasma on Wayland. The installer knows Arch/CachyOS, Fedora and Debian/Ubuntu packages, but I've only used it on CachyOS.

```bash
git clone https://github.com/8hodgsonkh/hazza-lead
cd hazza-lead
./install.sh
```

1. Restart your PC if it tells you to.
2. Open `~/.config/hazza-lead.conf` and set `dpi` to your mouse's DPI.
3. In System Settings, under Mouse, turn **pointer acceleration off**.
4. Start the game and move your mouse.

It starts by itself with the game and hands your mouse back when the game closes.

### Using it

Press **Pause** in game to switch it on or off. It only works while the game is the active window, and it rests while a menu is open.

| Setting | What it does |
|---|---|
| `strength` | `gentle`, `medium` or `strong`. If the camera feels jittery, try `gentle` |
| `dpi` | your mouse's DPI |
| `toggle_key` | the on/off key, if you don't have Pause or want another one |
| `start_on` | whether it's on when the game starts |
| `mouse` | leave on `auto` unless it picks the wrong mouse |

Settings are read when the game starts.

### If something's wrong

See what it's doing:

```bash
journalctl --user -u hazza-lead -f
```

- **"no mouse found":** restart your PC, so your new mouse access counts.
- **"could not take the mouse":** another mouse program (like input-remapper) is already holding it. Close that one first.
- **Get your mouse back right now:** `systemctl --user stop hazza-lead`

### Remove it

```bash
./uninstall.sh
```

## How it works

The camera behaves like a critically damped spring with a time constant of about 29.5 ms. If you know the spring, you can cancel most of it: push each movement harder at the start, then take the extra back over the next few milliseconds. The game smooths that, and what's left is close to what your hand did. The total movement never changes, so your sensitivity stays the same.

- [`filter.h`](filter.h) is the maths, the same on Linux and Windows.
- [`lead.c`](lead.c) sits between your mouse and the desktop on Linux.
- [`hazza_lead.py`](hazza_lead.py) waits for the game, finds your mouse and handles the on/off key.
- [`front.js`](front.js) runs inside KDE and says when the game is the active window.

On Windows your mouse goes to the game untouched, and [`hazza-lead.c`](windows/hazza-lead.c) adds the extra push on top as small movements of its own. Windows 11 only tells background programs about your mouse every 8 ms, so there it uses a slightly softer setting.

It doesn't do anything for controllers.

## Licence

[MIT](LICENSE). Not connected to or approved by the makers of Where Winds Meet.
