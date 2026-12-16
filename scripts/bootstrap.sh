#!/bin/bash
# Fetches the two source dependencies into the project folder and checks the build tools.
# Safe to run again: anything already present is left alone.
#
#   scripts/bootstrap.sh
set -euo pipefail
cd "$(dirname "$0")/.."

JUCE_TAG=8.0.13
CLAP_JUCE_COMMIT=cacbc07d54a86f35c2c4430ab37cdb57b6b746da

need() { command -v "$1" > /dev/null 2>&1 || { echo "Missing '$1'. $2"; exit 1; }; }
need git   "Install the Xcode Command Line Tools: xcode-select --install"
need cmake "Install it with: brew install cmake"

if [ ! -f JUCE/CMakeLists.txt ]; then
    echo "Fetching JUCE $JUCE_TAG ..."
    git clone --depth 1 --branch "$JUCE_TAG" https://github.com/juce-framework/JUCE.git JUCE
else
    echo "JUCE is already here ($(git -C JUCE describe --tags 2> /dev/null || echo 'unknown version'))."
fi

if [ ! -f clap-juce-extensions/CMakeLists.txt ]; then
    echo "Fetching clap-juce-extensions ..."
    git clone https://github.com/free-audio/clap-juce-extensions.git clap-juce-extensions
    git -C clap-juce-extensions checkout --quiet "$CLAP_JUCE_COMMIT"
    git -C clap-juce-extensions submodule update --init --recursive
else
    echo "clap-juce-extensions is already here."
fi

if ! command -v ninja > /dev/null 2>&1; then
    echo "Note: Ninja is not installed. The build still works with 'make', only more slowly (brew install ninja)."
fi
echo "Ready. Next: scripts/build.sh"
