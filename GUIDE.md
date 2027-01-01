# Hazza Camera Fix setup guide

Hazza Camera Fix takes the floaty feel out of the mouse camera in Where Winds Meet. Setting it up takes a few minutes.

**[Windows](#windows)** · **[Linux](#linux)** · **[Is it working?](#is-it-working)** · **[Make it feel right](#make-it-feel-right)**

> **Read this before you start: anything like this can end in a ban.** I think it's highly unlikely, because it only changes your mouse movement, never the game's files or memory. But nobody has said it's allowed, and on Windows the game can see that a program is moving your mouse. Use it at your own risk.

It only works with a mouse. Controllers aren't supported.

## Windows

For Windows 10 and 11. This is an early version: it works in the real game, but so far I've only tested it on Linux, not on a real Windows PC.

### 1. Download it

1. Go to the [latest release](https://github.com/8hodgsonkh/hazza-camera-fix/releases/latest) and download **hazza-camera-fix.exe**.
2. Make a new folder for it, for example `Hazza Camera Fix` in your Documents, and move the file there. It keeps its settings next to itself.

### 2. Turn off mouse acceleration

1. Press **Windows key + R**, type `main.cpl` and press **Enter**.
2. Open the **Pointer Options** tab.
3. Untick **Enhance pointer precision** and click **OK**.

Don't skip this one. With it on, Windows changes the small movements Hazza Camera Fix sends, and the camera will feel wrong.

### 3. Start it

1. Double-click **hazza-camera-fix.exe**.
2. If you see "Windows protected your PC", click **More info**, then **Run anyway**. Windows shows this because the program is new and not signed.
3. Windows asks if the app may make changes. Click **Yes**. It needs administrator rights because the game runs with them too.

You should now see a message that says **Ready**, and a small mouse icon by the clock. Can't see the icon? Click the **^** arrow next to the clock.

### 4. Set your DPI

1. Click the icon by the clock.
2. Open **Mouse DPI** and pick yours. If it isn't listed, pick **Another number...**, change the `dpi=` line, save the file, then quit Hazza Camera Fix and start it again.

Don't know your DPI? Your mouse's own software shows it. Until you find out, leave it on 1600: a wrong number mostly affects small, careful aiming.

### 5. Play

Start the game. Now check [if it's working](#is-it-working).

It doesn't start with Windows, so open it each time you want it. Before or after the game, both are fine.

### Windows problems

| What you see | What to do |
|---|---|
| "Smart App Control blocked an app" | Windows has no way to allow just one app here. I wouldn't turn that protection off just for this |
| A message about **Enhance pointer precision** | Do [step 2](#2-turn-off-mouse-acceleration) again, then restart Hazza Camera Fix. Some mouse software turns it back on |
| No beep when you press Pause in the game | Another program may be using that key. Change `toggle_key` in the settings file, for example to `F9`, and restart Hazza Camera Fix. Still nothing? Then it may not recognise your game: open an issue and add `hazza-camera-fix.log` |
| Your antivirus complains | Don't switch it off for this. You can read the code and [build it yourself](windows/build.sh) |

`hazza-camera-fix.log` is in the same folder as the program.

**Update it:** click the icon, pick **Quit**, and replace the old `hazza-camera-fix.exe` with the new one.

**Remove it:** click the icon, pick **Quit**, and delete the folder. Turn Enhance pointer precision back on if you liked it.

## Linux

You need **KDE Plasma on Wayland**. To check, open **System Settings** and go to **About this System**: it should say KDE Plasma, and **Graphics Platform: Wayland**.

| Your system | Does it work? |
|---|---|
| CachyOS, Arch | Yes. I play on CachyOS |
| Fedora, Ubuntu, Debian with KDE | It installs on Fedora 45, Ubuntu 24.04 and Debian 13, but I haven't played on them |
| Bazzite, SteamOS, Fedora Kinoite | No. The installer can't add what it needs there |
| GNOME, Hyprland and other desktops | No |

> **Good to know:** the installer lets your user read mice and keyboards (the `input` group), so it can see your mouse and the on/off key. Every program you run can then do the same, not just this one.

### 1. Install it

Open **Konsole** and paste this:

```bash
git clone https://github.com/8hodgsonkh/hazza-camera-fix
cd hazza-camera-fix
./install.sh
```

It asks for your password to add missing packages and give it access to your mouse. You won't see anything while you type it, that's normal.

If it says `git: command not found`, install that first: `sudo pacman -S git` on CachyOS and Arch, `sudo dnf install git` on Fedora, `sudo apt install git` on Ubuntu and Debian.

### 2. Restart your PC

Do this if the installer tells you to. Your mouse access only counts after a restart.

### 3. Turn off mouse acceleration

1. Open **System Settings** and go to **Mouse**.
2. Pick your mouse at the top.
3. Turn **pointer acceleration** off and click **Apply**.

### 4. Set your DPI

Open the settings file:

```bash
xdg-open ~/.config/hazza-camera-fix.conf
```

Change the number after `dpi =` to your mouse's DPI and save. Don't know it? Leave it on 1600 for now: a wrong number mostly affects small, careful aiming.

### 5. Play

Start the game and move your mouse. Now check [if it's working](#is-it-working).

From now on it starts with the game by itself, and hands your mouse back when the game closes.

### Linux problems

Start the game, then run this to see what it's doing. It should say **game found, ready**:

```bash
journalctl --user -u hazza-camera-fix -n 20
```

| What you see | What to do |
|---|---|
| "no mouse found" | Restart your PC, so your mouse access counts |
| "could not take the mouse" | Another mouse program, like input-remapper, is holding it. Close that one first |
| It picked the wrong mouse | Put your mouse's ID from `lsusb` after `mouse =` in the settings file, like `046d:c08b` |
| You want your mouse back right now | Run `systemctl --user stop hazza-camera-fix` |

**Update it:** open Konsole in the `hazza-camera-fix` folder and run `git pull`, then `./install.sh`. Your settings stay.

**Remove it:** run `./uninstall.sh` in the same folder. It also tells you how to take back the mouse and keyboard access.

## Is it working?

1. In the game, flick the camera left and right a few times. It should stop when your hand stops.
2. Press **Pause** and do the same again. The camera should drift on a little after every flick.
3. Press **Pause** again to switch it back on.

On Windows you hear a beep when you press Pause: high is on, low is off. The icon is green when it's on and grey when it's off. On Linux you see a small pop-up.

It rests while a menu or the cursor is showing, so your mouse is normal there.

## Make it feel right

Start with **medium**, and only change one thing at a time.

| How it feels | Try this |
|---|---|
| Jittery or twitchy | `gentle` |
| Still a bit floaty | `strong` |
| Small, careful aiming feels off | Check that your DPI is right |
| Too wild, or it shoots past | Check that mouse acceleration is off |

- **Windows:** click the icon by the clock and open **Strength**. It changes straight away.
- **Linux:** change `strength =` in the settings file, then restart the game.

Your sensitivity stays the same, so you don't have to change anything in the game.

No Pause key? Change `toggle_key` in the settings file, for example to `F9`.

## Still stuck?

[Open an issue](https://github.com/8hodgsonkh/hazza-camera-fix/issues) and say which system you're on and what happens. On Windows, add `hazza-camera-fix.log`. On Linux, add what the `journalctl` command above shows.
