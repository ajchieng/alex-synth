#!/bin/bash
# Runs every check that can run on this Mac:
#
#   1. the project's own tests (engine, factory presets, CLAP host)
#   2. pluginval at its strictest level on the VST3 and, if installed, the Audio Unit
#   3. Apple's auval on the installed Audio Unit (what Logic runs before it accepts a plug-in)
#
#   scripts/validate.sh [--no-windows] [build folder]      (default: build)
#
# The project's own tests and auval show nothing on screen. pluginval is an application: it
# starts up and opens the plug-in's window for some of its tests, which gets in the way of
# whoever is working at the machine. --no-windows leaves it out.
#
# pluginval is optional: brew install --cask pluginval
set -uo pipefail
cd "$(dirname "$0")/.."

NO_WINDOWS=0
if [ "${1:-}" = "--no-windows" ]; then NO_WINDOWS=1; shift; fi
DIR="${1:-build}"
ART="$DIR/Soliton_artefacts/Release"
PLUGINVAL="/Applications/pluginval.app/Contents/MacOS/pluginval"
AU="$HOME/Library/Audio/Plug-Ins/Components/Soliton.component"
[ -e "$AU" ] || AU="/Library/Audio/Plug-Ins/Components/Soliton.component"
FAILED=0

step() { echo; echo "== $1"; }
result() { if [ "$1" = 0 ]; then echo "   PASS  $2"; else echo "   FAIL  $2"; FAILED=1; fi; }

step "Project tests"
(cd "$DIR" && ctest --output-on-failure -C Release); result $? "ctest"

if [ "$NO_WINDOWS" = 1 ]; then
    echo; echo "pluginval skipped (--no-windows)."
elif [ -x "$PLUGINVAL" ]; then
    step "pluginval, strictness 10: VST3"
    "$PLUGINVAL" --strictness-level 10 --validate-in-process --timeout-ms 900000 --validate "$PWD/$ART/VST3/Soliton.vst3" | tail -3
    result "${PIPESTATUS[0]}" "pluginval VST3"
    if [ -e "$AU" ]; then
        step "pluginval, strictness 10: Audio Unit"
        "$PLUGINVAL" --strictness-level 10 --validate-in-process --timeout-ms 900000 --validate "$AU" | tail -3
        result "${PIPESTATUS[0]}" "pluginval AU"
    fi
else
    echo; echo "pluginval is not installed; skipped (brew install --cask pluginval)."
fi

if [ -e "$AU" ]; then
    step "auval"
    auval -v aumu Sltn Chng | tail -4
    result "${PIPESTATUS[0]}" "auval"
else
    echo; echo "The Audio Unit is not installed; auval skipped (scripts/install-local.sh)."
fi

echo
if [ "$FAILED" = 0 ]; then echo "All checks passed."; else echo "Some checks FAILED."; fi
exit $FAILED
