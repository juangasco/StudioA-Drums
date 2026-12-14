#!/usr/bin/env bash
# Builds the macOS installer (.pkg) from the Release build.
#   installer/mac/build_pkg.sh <artefacts dir> <version> <output.pkg>
set -euo pipefail

ART="$1"; VERSION="$2"; OUT="$3"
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

# Samples: no payload, the script downloads them into the user's Music folder
samples_pkg () {  # id set
    local id="$1" set="$2"
    mkdir -p "$WORK/scripts-$id"
    sed -e "s|@SET@|$set|g" -e "s|@REPO@|$REPO|g" -e "s|@TAG@|$SAMPLES_TAG|g" \
        -e "s|@PREFIX@|$ASSET_PREFIX|g" -e "s|@FOLDER@|$MUSIC_FOLDER|g" \
        "$HERE/samples-postinstall.sh" > "$WORK/scripts-$id/postinstall"
    chmod +x "$WORK/scripts-$id/postinstall"
    pkgbuild --nopayload --scripts "$WORK/scripts-$id" --identifier "$BUNDLE_ID.pkg.$id" \
        --version "$VERSION" "$WORK/pkgs/$id.pkg"
}
samples_pkg samples-normalized Normalized
samples_pkg samples-original Original

cat > "$WORK/res/welcome.txt" <<EOF
$PRODUCT $VERSION

This installs the plugin (VST3, AU, CLAP) and the standalone app, and can download the samples.

Samples: choose ONE set in "Customize" (Normalized is selected by default). They are downloaded during the installation, so you need an internet connection. They go to your Music folder: ~/Music/$MUSIC_FOLDER/Samples.

If you already have the samples somewhere else, untick the samples and choose your folder in the plugin with "Samples folder...".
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
        <line choice="samples-normalized"/>
        <line choice="samples-original"/>
    </choices-outline>
    <choice id="vst3" title="VST3 plugin" description="/Library/Audio/Plug-Ins/VST3"><pkg-ref id="$BUNDLE_ID.pkg.vst3"/></choice>
    <choice id="au" title="Audio Unit (AU) plugin" description="/Library/Audio/Plug-Ins/Components (Logic, GarageBand...)"><pkg-ref id="$BUNDLE_ID.pkg.au"/></choice>
    <choice id="clap" title="CLAP plugin" description="/Library/Audio/Plug-Ins/CLAP"><pkg-ref id="$BUNDLE_ID.pkg.clap"/></choice>
    <choice id="app" title="Standalone app" description="/Applications"><pkg-ref id="$BUNDLE_ID.pkg.app"/></choice>
    <choice id="samples-normalized" title="Samples: Normalized (recommended)" start_selected="true"
            description="Downloads the normalized samples (internet needed). Choose only one sample set."><pkg-ref id="$BUNDLE_ID.pkg.samples-normalized"/></choice>
    <choice id="samples-original" title="Samples: Original" start_selected="false"
            description="Downloads the samples with the levels as recorded (internet needed). Choose only one sample set."><pkg-ref id="$BUNDLE_ID.pkg.samples-original"/></choice>
    <pkg-ref id="$BUNDLE_ID.pkg.vst3">vst3.pkg</pkg-ref>
    <pkg-ref id="$BUNDLE_ID.pkg.au">au.pkg</pkg-ref>
    <pkg-ref id="$BUNDLE_ID.pkg.clap">clap.pkg</pkg-ref>
    <pkg-ref id="$BUNDLE_ID.pkg.app">app.pkg</pkg-ref>
    <pkg-ref id="$BUNDLE_ID.pkg.samples-normalized">samples-normalized.pkg</pkg-ref>
    <pkg-ref id="$BUNDLE_ID.pkg.samples-original">samples-original.pkg</pkg-ref>
</installer-gui-script>
EOF

productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" \
    --resources "$WORK/res" --version "$VERSION" "$OUT"
rm -rf "$WORK"
echo "Built $OUT"
