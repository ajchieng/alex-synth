#!/bin/bash
# Removes Soliton's plug-ins and application. Your own presets, wavetables and samples in
# ~/Music/Soliton are left alone.
#
#   scripts/uninstall-macos.sh           current user's copies
#   sudo scripts/uninstall-macos.sh      also the copies the installer put in /Library and /Applications
set -uo pipefail

remove() { if [ -e "$1" ]; then rm -rf "$1" && echo "removed $1"; fi; }

for base in "$HOME/Library/Audio/Plug-Ins" "/Library/Audio/Plug-Ins"; do
    remove "$base/Components/Soliton.component"
    remove "$base/VST3/Soliton.vst3"
    remove "$base/CLAP/Soliton.clap"
done
remove "/Applications/Soliton.app"
remove "$HOME/Applications/Soliton.app"

if [ "$(id -u)" = 0 ]; then
    for id in com.chieng.soliton.au com.chieng.soliton.vst3 com.chieng.soliton.clap com.chieng.soliton.app; do
        pkgutil --forget "$id" > /dev/null 2>&1 && echo "forgot installer receipt $id"
    done
fi
echo "Done."
