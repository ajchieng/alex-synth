#!/bin/bash
# Builds the release (universal: Apple silicon + Intel) and wraps it in a macOS installer:
#
#   dist/Soliton-<version>-macOS.pkg
#
# The installer lets the user pick Audio Unit, VST3, CLAP and the standalone application.
#
# Signing. Without any settings the bundles get a local ("ad-hoc") signature and the installer is
# unsigned: fine for your own machines, but Gatekeeper warns on anyone else's. For a public
# release set these (they need a paid Apple Developer account):
#
#   SIGN_APP="Developer ID Application: Your Name (TEAMID)"
#   SIGN_INSTALLER="Developer ID Installer: Your Name (TEAMID)"
#   NOTARY_PROFILE="soliton-notary"     # created once with:
#                                       #   xcrun notarytool store-credentials soliton-notary \
#                                       #       --apple-id you@example.com --team-id TEAMID
#
#   SIGN_APP=... SIGN_INSTALLER=... NOTARY_PROFILE=... scripts/package-macos.sh
#
#   scripts/package-macos.sh --skip-build     package what is already in ./build-release
set -euo pipefail
cd "$(dirname "$0")/.."

BUILD=build-release
ART="$BUILD/Soliton_artefacts/Release"
STAGE="$BUILD/package"
DIST=dist
SIGN_APP="${SIGN_APP:-}"
SIGN_INSTALLER="${SIGN_INSTALLER:-}"
NOTARY_PROFILE="${NOTARY_PROFILE:-}"

if [ "${1:-}" != "--skip-build" ]; then
    GENERATOR=()
    if command -v ninja > /dev/null 2>&1; then GENERATOR=(-G Ninja); fi
    cmake -S . -B "$BUILD" ${GENERATOR[@]+"${GENERATOR[@]}"} -DCMAKE_BUILD_TYPE=Release -DSOLITON_UNIVERSAL=ON -DSOLITON_COPY_AFTER_BUILD=OFF
    cmake --build "$BUILD" --config Release --parallel
fi

VERSION=$(sed -n 's/^project(Soliton VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[ -n "$VERSION" ] || { echo "Could not read the version from CMakeLists.txt"; exit 1; }
for b in AU/Soliton.component VST3/Soliton.vst3 Standalone/Soliton.app; do
    [ -e "$ART/$b" ] || { echo "Missing $ART/$b"; exit 1; }
done
HAVE_CLAP=0; [ -e "$ART/CLAP/Soliton.clap" ] && HAVE_CLAP=1

echo "Packaging Soliton $VERSION"
rm -rf "$STAGE"; mkdir -p "$STAGE/au" "$STAGE/vst3" "$STAGE/clap" "$STAGE/app" "$STAGE/pkg" "$STAGE/resources" "$DIST"
cp -R "$ART/AU/Soliton.component"  "$STAGE/au/"
cp -R "$ART/VST3/Soliton.vst3"     "$STAGE/vst3/"
cp -R "$ART/Standalone/Soliton.app" "$STAGE/app/"
[ "$HAVE_CLAP" = 1 ] && cp -R "$ART/CLAP/Soliton.clap" "$STAGE/clap/"

# ---- sign the bundles --------------------------------------------------------------------
sign() {
    if [ -n "$SIGN_APP" ]; then
        codesign --force --timestamp --options runtime --sign "$SIGN_APP" "$1"
    else
        codesign --force --sign - "$1"
    fi
    codesign --verify --strict --all-architectures "$1"
}
sign "$STAGE/au/Soliton.component"
sign "$STAGE/vst3/Soliton.vst3"
sign "$STAGE/app/Soliton.app"
[ "$HAVE_CLAP" = 1 ] && sign "$STAGE/clap/Soliton.clap"

for b in "$STAGE/au/Soliton.component" "$STAGE/vst3/Soliton.vst3" "$STAGE/app/Soliton.app"; do
    name=$(basename "$b"); exe="$b/Contents/MacOS/Soliton"
    echo "  $name: $(lipo -archs "$exe")"
done

# ---- one component package per format ------------------------------------------------------
# By default the installer "relocates": if it finds a bundle with the same identifier anywhere
# on the disk (a copy in a build folder, an application the user moved) it installs over that
# one instead of into the folder named here. Plug-ins have to land where hosts look, so that is
# switched off, as is the version check that would refuse to put an older release back.
component() {      # <folder> <install location> <identifier suffix>
    local plist="$STAGE/$3-components.plist" i=0
    pkgbuild --analyze --root "$STAGE/$1" "$plist" > /dev/null
    while /usr/libexec/PlistBuddy -c "Print :$i" "$plist" > /dev/null 2>&1; do
        for key in BundleIsRelocatable BundleIsVersionChecked; do
            /usr/libexec/PlistBuddy -c "Delete :$i:$key" "$plist" > /dev/null 2>&1 || true
            /usr/libexec/PlistBuddy -c "Add :$i:$key bool false" "$plist"
        done
        i=$((i + 1))
    done
    [ "$i" -gt 0 ] || { echo "No bundle found in $STAGE/$1"; exit 1; }
    pkgbuild --quiet --root "$STAGE/$1" --component-plist "$plist" --install-location "$2" \
             --identifier "com.chieng.soliton.$3" --version "$VERSION" "$STAGE/pkg/soliton-$3.pkg"
}
component au   "/Library/Audio/Plug-Ins/Components" au
component vst3 "/Library/Audio/Plug-Ins/VST3"       vst3
component app  "/Applications"                      app
[ "$HAVE_CLAP" = 1 ] && component clap "/Library/Audio/Plug-Ins/CLAP" clap

# ---- the installer ---------------------------------------------------------------------------
cat > "$STAGE/resources/welcome.txt" <<TXT
Soliton $VERSION

A hybrid wavetable, sample and granular synthesizer.

This installer adds the plug-in formats you choose on the next page:

  Audio Unit    Logic Pro, GarageBand, MainStage
  VST3          Ableton Live, Cubase, FL Studio, Studio One, Reaper and others
  CLAP          Bitwig Studio, Reaper, Studio One and others
  Application   Soliton on its own, without a host

Requires macOS 10.15 or later, on Apple silicon or Intel.
TXT

CLAP_LINE=""; CLAP_CHOICE=""; CLAP_REF=""
if [ "$HAVE_CLAP" = 1 ]; then
    CLAP_LINE='<line choice="clap"/>'
    CLAP_CHOICE='<choice id="clap" title="CLAP" description="For Bitwig Studio, Reaper, Studio One and other CLAP hosts."><pkg-ref id="com.chieng.soliton.clap"/></choice>'
    CLAP_REF="<pkg-ref id=\"com.chieng.soliton.clap\" version=\"$VERSION\">soliton-clap.pkg</pkg-ref>"
fi

cat > "$STAGE/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Soliton $VERSION</title>
    <welcome file="welcome.txt" mime-type="text/plain"/>
    <options customize="always" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <volume-check>
        <allowed-os-versions>
            <os-version min="10.15"/>
        </allowed-os-versions>
    </volume-check>
    <domains enable_localSystem="true"/>
    <choices-outline>
        <line choice="au"/>
        <line choice="vst3"/>
        $CLAP_LINE
        <line choice="app"/>
    </choices-outline>
    <choice id="au" title="Audio Unit" description="For Logic Pro, GarageBand and MainStage."><pkg-ref id="com.chieng.soliton.au"/></choice>
    <choice id="vst3" title="VST3" description="For Ableton Live, Cubase, FL Studio, Studio One, Reaper and other VST3 hosts."><pkg-ref id="com.chieng.soliton.vst3"/></choice>
    $CLAP_CHOICE
    <choice id="app" title="Standalone application" description="Soliton on its own, in the Applications folder."><pkg-ref id="com.chieng.soliton.app"/></choice>
    <pkg-ref id="com.chieng.soliton.au" version="$VERSION">soliton-au.pkg</pkg-ref>
    <pkg-ref id="com.chieng.soliton.vst3" version="$VERSION">soliton-vst3.pkg</pkg-ref>
    $CLAP_REF
    <pkg-ref id="com.chieng.soliton.app" version="$VERSION">soliton-app.pkg</pkg-ref>
</installer-gui-script>
XML

OUT="$DIST/Soliton-$VERSION-macOS.pkg"
rm -f "$OUT"
SIGN_ARGS=()      # (the ${X[@]+...} form below is what bash 3.2, as shipped with macOS, needs for an empty array)
if [ -n "$SIGN_INSTALLER" ]; then SIGN_ARGS=(--sign "$SIGN_INSTALLER" --timestamp); fi
productbuild --quiet --distribution "$STAGE/distribution.xml" --package-path "$STAGE/pkg" --resources "$STAGE/resources" \
             ${SIGN_ARGS[@]+"${SIGN_ARGS[@]}"} "$OUT"

# macOS's own installer tool has to accept what was just written
installer -dominfo -pkg "$OUT" 2> /dev/null | grep -q LocalSystem \
    || { echo "The macOS installer does not accept $OUT: check distribution.xml in $STAGE"; exit 1; }

# ---- notarize ----------------------------------------------------------------------------------
if [ -n "$NOTARY_PROFILE" ] && [ -n "$SIGN_INSTALLER" ]; then
    echo "Sending the installer to Apple for notarization (this takes a few minutes) ..."
    xcrun notarytool submit "$OUT" --keychain-profile "$NOTARY_PROFILE" --wait
    xcrun stapler staple "$OUT"
fi

echo
echo "Wrote $OUT ($(du -h "$OUT" | cut -f1 | tr -d ' '))"
if [ -z "$SIGN_INSTALLER" ]; then
    echo "Not signed with a Developer ID and not notarized: on another Mac, Gatekeeper will refuse to"
    echo "open it by double-click (right-click > Open works). See the top of this script."
fi
