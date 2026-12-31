#!/usr/bin/env bash
# Takes everything out again. Your settings file stays unless you add --all.
set -uo pipefail
conf="${XDG_CONFIG_HOME:-$HOME/.config}"
systemctl --user disable --now hazza-lead.service 2>/dev/null
rm -rf "$HOME/.local/share/hazza-lead" "$conf/systemd/user/hazza-lead.service"
systemctl --user daemon-reload
if [ -e /etc/udev/rules.d/85-hazza-lead.rules ]; then sudo rm -f /etc/udev/rules.d/85-hazza-lead.rules /etc/modules-load.d/hazza-lead.conf; fi
[ "${1:-}" = --all ] && rm -f "$conf/hazza-lead.conf"
echo "Hazza Lead is gone. Your user is still in the \"input\" group, because other programs may need that."
echo "To leave it: sudo gpasswd -d $USER input"
