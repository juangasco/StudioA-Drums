#!/usr/bin/env bash
# Installs the plugin for the current user, and the samples when they come with it
# (both sets, "Normalized Samples" and "Original Samples", into <Music>/<MUSIC_FOLDER>/Samples).
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=/dev/null
. "$HERE/config.env"

case "${1:-}" in
    -h|--help) sed -n '2,4p' "$0"; exit 0 ;;
esac

echo "Installing $PRODUCT"

mkdir -p "$HOME/.vst3" "$HOME/.clap" "$HOME/.local/bin"
if [ -d "$HERE/VST3/$PRODUCT.vst3" ]; then
    rm -rf "$HOME/.vst3/$PRODUCT.vst3"
    cp -R "$HERE/VST3/$PRODUCT.vst3" "$HOME/.vst3/"
    echo "  VST3       -> ~/.vst3"
fi
if [ -f "$HERE/CLAP/$PRODUCT.clap" ]; then
    cp "$HERE/CLAP/$PRODUCT.clap" "$HOME/.clap/"
    echo "  CLAP       -> ~/.clap"
fi
if [ -f "$HERE/Standalone/$PRODUCT" ]; then
    cp "$HERE/Standalone/$PRODUCT" "$HOME/.local/bin/"
    chmod +x "$HOME/.local/bin/$PRODUCT"
    echo "  Standalone -> ~/.local/bin"
fi

# Samples go where the plugin looks by default: <Music folder>/<MUSIC_FOLDER>/Samples
MUSIC_DIR="$(xdg-user-dir MUSIC 2>/dev/null || true)"
if [ -z "$MUSIC_DIR" ] || [ "$MUSIC_DIR" = "$HOME" ]; then MUSIC_DIR="$HOME/Music"; fi
DEST="$MUSIC_DIR/$MUSIC_FOLDER/Samples"

if [ -d "$HERE/Samples" ]; then
    if [ -t 0 ]; then
        echo
        read -r -p "Samples folder [$DEST]: " ans
        if [ -n "$ans" ]; then
            DEST="${ans/#\~/$HOME}"
            echo "  Choose this folder in the plugin with \"Samples folder...\"."
        fi
    fi
    mkdir -p "$DEST"
    for SET in "Normalized Samples" "Original Samples"; do
        if [ -d "$HERE/Samples/$SET" ]; then
            rm -rf "${DEST:?}/$SET"
            cp -R "$HERE/Samples/$SET" "$DEST/"
        fi
    done
    echo "  Samples    -> $DEST"
    echo "  (choose Normalized or Original with the menu next to \"Samples folder...\" in the plugin)"
else
    echo
    echo "Samples: download $ASSET_PREFIX-Samples-Normalized.zip and/or -Original.zip from"
    echo "  https://github.com/$REPO/releases"
    echo "and unzip them into $DEST"
fi

echo
echo "Done. Rescan plugins in your DAW."
