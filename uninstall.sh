#!/usr/bin/env bash
# Takes everything out again. Your settings file stays unless you add --all.
set -uo pipefail
conf="${XDG_CONFIG_HOME:-$HOME/.config}"
systemctl --user disable --now hazza-camera-fix.service 2>/dev/null
rm -rf "$HOME/.local/share/hazza-camera-fix" "$conf/systemd/user/hazza-camera-fix.service"
systemctl --user daemon-reload
if [ -e /etc/udev/rules.d/85-hazza-camera-fix.rules ]; then sudo rm -f /etc/udev/rules.d/85-hazza-camera-fix.rules /etc/modules-load.d/hazza-camera-fix.conf; fi
[ "${1:-}" = --all ] && rm -f "$conf/hazza-camera-fix.conf"
echo "Hazza Camera Fix is gone. Your user is still in the \"input\" group, because other programs may need that."
echo "To leave it: sudo gpasswd -d $USER input"
