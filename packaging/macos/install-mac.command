#!/bin/bash
# dvd.drum - macOS installer
# Moves the plugins into the plug-in folders, removes the download quarantine and signs them
# ad hoc, so Ableton loads them without a Gatekeeper warning.
# Double-click in Finder, or run:  bash install-mac.command

set -euo pipefail
cd "$(dirname "$0")"

NAME="dvd.drum"

# VST3: the system folder if it is writable, otherwise the user folder.
VST3_DIR="/Library/Audio/Plug-Ins/VST3"
if [ ! -w "$VST3_DIR" ]; then
    VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
fi
AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"

install_bundle () {
    local src="$1" dest_dir="$2"
    if [ ! -d "$src" ]; then
        echo "  - $src not found, skipped"
        return
    fi
    mkdir -p "$dest_dir"
    rm -rf "$dest_dir/$src"
    mv "$src" "$dest_dir/"
    xattr -dr com.apple.quarantine "$dest_dir/$src" 2>/dev/null || true
    codesign --force --deep --sign - "$dest_dir/$src"
    echo "  ✓ $dest_dir/$src"
}

echo "Installing $NAME ..."
install_bundle "$NAME.vst3" "$VST3_DIR"
install_bundle "$NAME.component" "$AU_DIR"

# Make macOS rescan Audio Units.
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo
echo "Done. Rescan plug-ins in Ableton (Settings > Plug-Ins > Rescan)."
echo "Manual steps and help: LIES-MICH-MAC.txt"
read -r -p "Press Enter to close." _ || true
