#!/usr/bin/env bash
# Installs Hazza Camera Fix for the user who runs it. Asks for your password only for packages and mouse access.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
app="$HOME/.local/share/hazza-camera-fix"; conf="${XDG_CONFIG_HOME:-$HOME/.config}"; units="$conf/systemd/user"

[ "$(id -u)" != 0 ] || { echo "Run this as your normal user, without sudo."; exit 1; }
command -v kwin_wayland >/dev/null || { echo "This needs KDE Plasma (Wayland), and I can't find it on this PC."; exit 1; }
[ "${XDG_SESSION_TYPE:-}" != x11 ] || echo "Heads up: you're on X11. This is only tested on Plasma Wayland."

ready() { command -v gcc && command -v pkg-config && pkg-config --exists libevdev && /usr/bin/python3 -c 'import evdev, gi'; }
if ! ready >/dev/null 2>&1; then
    echo "Installing what it needs..."
    if command -v pacman >/dev/null; then sudo pacman -S --needed gcc pkgconf libevdev python-evdev python-gobject
    elif command -v dnf >/dev/null; then sudo dnf install gcc pkgconf-pkg-config libevdev-devel python3-evdev python3-gobject
    elif command -v apt-get >/dev/null; then sudo apt-get install gcc pkg-config libevdev-dev python3-evdev python3-gi
    else echo "I don't know this distro. Install gcc, pkg-config, libevdev (with headers), python-evdev and python-gobject, then run this again."; exit 1; fi
    ready >/dev/null || { echo "Something is still missing, see above."; exit 1; }
fi

echo "Building..."
mkdir -p "$app" "$units"
gcc -O2 -Wall -o "$app/lead.new" lead.c $(pkg-config --cflags --libs libevdev) -lm
mv "$app/lead.new" "$app/lead"
install -m 644 hazza_camera_fix.py front.js "$app/"
install -m 644 hazza-camera-fix.service "$units/"
[ -e "$conf/hazza-camera-fix.conf" ] || install -m 644 hazza-camera-fix.conf "$conf/"

relog=
if ! id -nG "$USER" | grep -qw input; then
    echo "Giving your user access to mice and keyboards (the \"input\" group)..."
    sudo usermod -aG input "$USER"
fi
id -nG | grep -qw input || relog=1
if [ ! -w /dev/uinput ] || [ -n "$relog" ]; then
    echo 'KERNEL=="uinput", GROUP="input", MODE="0660", OPTIONS+="static_node=uinput"' | sudo tee /etc/udev/rules.d/85-hazza-camera-fix.rules >/dev/null
    echo uinput | sudo tee /etc/modules-load.d/hazza-camera-fix.conf >/dev/null
    sudo modprobe uinput
    sudo udevadm control --reload
    sudo udevadm trigger --name-match=uinput || true
fi

systemctl --user daemon-reload
systemctl --user enable hazza-camera-fix.service
echo
if [ -n "$relog" ]; then echo "Done. RESTART YOUR PC once, then just start the game."
else systemctl --user restart hazza-camera-fix.service; echo "Done. Just start the game."; fi
echo "Set your mouse's DPI in $conf/hazza-camera-fix.conf. The Pause key switches the fix on and off in game."
