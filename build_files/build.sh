#!/usr/bin/env bash
set -euxo pipefail

cp -rf /ctx/system_files/. /
chmod 0755 /usr/bin/oyun-optimizer /usr/libexec/oyunos-apps

# Fail the build early if the base stops shipping something we rely on.
for tool in gamescope umu-run python3 flatpak kdialog; do
    command -v "$tool"
done

# Windows-like taskbar. Replaces the default panel for newly created users.
panel=/usr/share/plasma/layout-templates/org.kde.plasma.desktop.defaultPanel/contents/layout.js
test -f "$panel"
cp /usr/share/oyunos/panel.js "$panel"

# Only the display name changes: Bazzite's own tools rely on the other fields.
sed -i 's/^PRETTY_NAME=.*/PRETTY_NAME="OyunOS (Bazzite based)"/' /usr/lib/os-release

systemctl enable oyunos-apps.service
systemctl --global enable oyun-optimizer-sync.timer
