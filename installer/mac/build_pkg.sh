#!/usr/bin/env bash
# Builds the macOS installer (.pkg) from the Release build.
#   installer/mac/build_pkg.sh <artefacts dir> <version> <output.pkg> [samples dir]
# The samples dir holds "Normalized Samples" and "Original Samples"; both are installed.
set -euo pipefail

ART="$1"; VERSION="$2"; OUT="$3"; SAMPLES="${4:-}"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=/dev/null
. "$HERE/../config.env"

WORK="$(mktemp -d)"
mkdir -p "$WORK/pkgs" "$WORK/res"

# One component package per format. Not relocatable: always install to the standard folder.
component () {  # id source-bundle install-location [scripts-dir]
    local id="$1" src="$2" loc="$3" scripts="${4:-}"
    local root="$WORK/root-$id"
    mkdir -p "$root"
    cp -R "$src" "$root/"
    pkgbuild --analyze --root "$root" "$WORK/$id.plist" >/dev/null
    /usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$WORK/$id.plist" 2>/dev/null || true
    /usr/libexec/PlistBuddy -c "Set :0:BundleOverwriteAction upgrade" "$WORK/$id.plist" 2>/dev/null || true
    # (no empty arrays: macOS bash 3.2 treats them as unbound with set -u)
    if [ -n "$scripts" ]; then
        pkgbuild --root "$root" --component-plist "$WORK/$id.plist" --install-location "$loc" \
            --identifier "$BUNDLE_ID.pkg.$id" --version "$VERSION" --scripts "$scripts" "$WORK/pkgs/$id.pkg"
    else
        pkgbuild --root "$root" --component-plist "$WORK/$id.plist" --install-location "$loc" \
            --identifier "$BUNDLE_ID.pkg.$id" --version "$VERSION" "$WORK/pkgs/$id.pkg"
    fi
}

# AU: refresh the Audio Unit cache after installing
mkdir -p "$WORK/scripts-au"
cat > "$WORK/scripts-au/postinstall" <<'EOF'
#!/bin/bash
killall -9 AudioComponentRegistrar 2>/dev/null || true
exit 0
EOF
chmod +x "$WORK/scripts-au/postinstall"

component vst3 "$ART/VST3/$PRODUCT.vst3"        /Library/Audio/Plug-Ins/VST3
component au   "$ART/AU/$PRODUCT.component"     /Library/Audio/Plug-Ins/Components "$WORK/scripts-au"
component clap "$ART/CLAP/$PRODUCT.clap"        /Library/Audio/Plug-Ins/CLAP
component app  "$ART/Standalone/$PRODUCT.app"   /Applications

# Samples: installed to a staging folder, then moved to the user's Music folder by the postinstall script
HAS_SAMPLES=0
if [ -n "$SAMPLES" ]; then
    for set in "Normalized Samples" "Original Samples"; do
        [ -d "$SAMPLES/$set" ] || { echo "Missing $SAMPLES/$set"; exit 1; }
    done
    root="$WORK/root-samples/Samples"
    mkdir -p "$root"
    cp -R "$SAMPLES/Normalized Samples" "$SAMPLES/Original Samples" "$root/"
    find "$root" -name ".DS_Store" -delete
    mkdir -p "$WORK/scripts-samples"
    sed -e "s|@FOLDER@|$MUSIC_FOLDER|g" "$HERE/samples-postinstall.sh" > "$WORK/scripts-samples/postinstall"
    chmod +x "$WORK/scripts-samples/postinstall"
    pkgbuild --root "$WORK/root-samples" --install-location "/Library/Application Support/GCO Studios/$MUSIC_FOLDER" \
        --scripts "$WORK/scripts-samples" --identifier "$BUNDLE_ID.pkg.samples" --version "$VERSION" "$WORK/pkgs/samples.pkg"
    HAS_SAMPLES=1
fi

cat > "$WORK/res/welcome.txt" <<EOF
$PRODUCT $VERSION

This installs the plugin (VST3, AU, CLAP), the standalone app and the samples.

The samples go to your Music folder: ~/Music/$MUSIC_FOLDER/Samples. Both sample sets are installed (Normalized and Original); choose which one plays with the menu next to "Samples folder..." in the plugin. To keep them somewhere else, move the Samples folder after installing and choose it in the plugin with "Samples folder...".

To install only some of the parts, use "Customize".
EOF

cat > "$WORK/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>$PRODUCT $VERSION</title>
    <welcome file="welcome.txt" mime-type="text/plain"/>
    <options customize="always" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
    <choices-outline>
        <line choice="vst3"/>
        <line choice="au"/>
        <line choice="clap"/>
        <line choice="app"/>
$( [ $HAS_SAMPLES = 1 ] && echo '        <line choice="samples"/>' || true )
    </choices-outline>
    <choice id="vst3" title="VST3 plugin" description="/Library/Audio/Plug-Ins/VST3"><pkg-ref id="$BUNDLE_ID.pkg.vst3"/></choice>
    <choice id="au" title="Audio Unit (AU) plugin" description="/Library/Audio/Plug-Ins/Components (Logic, GarageBand...)"><pkg-ref id="$BUNDLE_ID.pkg.au"/></choice>
    <choice id="clap" title="CLAP plugin" description="/Library/Audio/Plug-Ins/CLAP"><pkg-ref id="$BUNDLE_ID.pkg.clap"/></choice>
    <choice id="app" title="Standalone app" description="/Applications"><pkg-ref id="$BUNDLE_ID.pkg.app"/></choice>
$( [ $HAS_SAMPLES = 1 ] && echo "    <choice id=\"samples\" title=\"Samples (Normalized and Original)\" description=\"~/Music/$MUSIC_FOLDER/Samples\"><pkg-ref id=\"$BUNDLE_ID.pkg.samples\"/></choice>" || true )
    <pkg-ref id="$BUNDLE_ID.pkg.vst3">vst3.pkg</pkg-ref>
    <pkg-ref id="$BUNDLE_ID.pkg.au">au.pkg</pkg-ref>
    <pkg-ref id="$BUNDLE_ID.pkg.clap">clap.pkg</pkg-ref>
    <pkg-ref id="$BUNDLE_ID.pkg.app">app.pkg</pkg-ref>
$( [ $HAS_SAMPLES = 1 ] && echo "    <pkg-ref id=\"$BUNDLE_ID.pkg.samples\">samples.pkg</pkg-ref>" || true )
</installer-gui-script>
EOF

productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" \
    --resources "$WORK/res" --version "$VERSION" "$OUT"
rm -rf "$WORK"
echo "Built $OUT"
