# Hazza Camera Fix

**Takes the floaty feel out of the camera in Where Winds Meet. For Linux with KDE Plasma, and an early version for Windows 10 and 11.**

### [Download for Windows](https://github.com/8hodgsonkh/hazza-camera-fix/releases/latest) · [Windows setup](GUIDE.md#windows) · [Linux setup](GUIDE.md#linux)

The game puts your camera on a spring, so it trails behind your hand. On a quick flick, the spring adds about 130 ms before the camera settles. With Hazza Camera Fix it adds about 26 ms.

I measured that by filming the game with the same recorded mouse movement played back with and without the fix. It's one PC and one mouse, so your numbers may differ a bit.

## Read this first

- **Anything like this can end in a ban. I think it's highly unlikely, but I can't promise it.** It only changes your mouse movement before the game gets it, never the game's files or memory. But nobody has said it's allowed, and I don't know how the game's anti-cheat sees it. Use it at your own risk.
- **On Windows, the game can tell a program is moving your mouse.** Windows marks those movements, and Hazza Camera Fix doesn't hide that.
- **On Linux, it needs access to your mouse and keyboard.** The installer adds you to Linux's `input` group so it can read the mouse and the on/off key. Every program you run can then do the same, not just this one.

## Get it

**[Follow the setup guide](GUIDE.md)**, for [Windows](GUIDE.md#windows) and [Linux](GUIDE.md#linux). It takes a few minutes.

- **Windows 10 and 11:** one small program, no driver. It's an early version: it works in the real game, but I could only test that on Linux (through Wine), not on real Windows yet. There the camera settled about 54 ms after the hand instead of 165 ms, and 65 ms when I copied how Windows 11 slows down mouse data. Those numbers include the delay of the game and the screen.
- **Linux:** KDE Plasma on Wayland. I use it on CachyOS. It also installs on Fedora, Ubuntu and Debian.

Press **Pause** in game to switch it on or off. It rests whenever a menu or the cursor is showing.

## How it works

The camera behaves like a critically damped spring with a time constant of about 29.5 ms. If you know the spring, you can cancel most of it: push each movement harder at the start, then take the extra back over the next few milliseconds. The game smooths that, and what's left is close to what your hand did. The total movement never changes, so your sensitivity stays the same.

- [`filter.h`](filter.h) is the maths, the same on Linux and Windows.
- [`lead.c`](lead.c) sits between your mouse and the desktop on Linux.
- [`hazza_camera_fix.py`](hazza_camera_fix.py) waits for the game, finds your mouse and handles the on/off key.
- [`front.js`](front.js) runs inside KDE and says when the game is the active window.

On Windows your mouse goes to the game untouched, and [`hazza-camera-fix.c`](windows/hazza-camera-fix.c) adds the extra push on top as small movements of its own. Windows 11 only tells background programs about your mouse every 8 ms, so there it uses a slightly softer setting.

It doesn't do anything for controllers.

## Licence

[MIT](LICENSE). Not connected to or approved by the makers of Where Winds Meet.
