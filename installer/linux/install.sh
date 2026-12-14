#!/usr/bin/env bash
# Installs the plugin for the current user and, optionally, downloads the samples.
#   ./install.sh                       asks which sample set to download
#   ./install.sh --samples normalized  (or original, or none) without asking
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=/dev/null
. "$HERE/config.env"

SAMPLES=""
while [ $# -gt 0 ]; do
    case "$1" in
        --samples) SAMPLES="${2:-}"; shift 2 ;;
        --samples=*) SAMPLES="${1#*=}"; shift ;;
        -h|--help) sed -n '2,5p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1"; exit 1 ;;
    esac
done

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

if [ -z "$SAMPLES" ]; then
    if [ -t 0 ]; then
        echo
        echo "Download the samples now? (internet connection needed)"
        echo "  1) Normalized samples (recommended)"
        echo "  2) Original samples (levels as recorded)"
        echo "  3) No, I already have them / I'll install them myself"
        read -r -p "Choose 1, 2 or 3 [1]: " ans
        case "${ans:-1}" in 1) SAMPLES=normalized ;; 2) SAMPLES=original ;; *) SAMPLES=none ;; esac
    else
        SAMPLES=none
    fi
fi

case "$SAMPLES" in
    normalized) SET="Normalized" ;;
    original)   SET="Original" ;;
    none|"")    SET="" ;;
    *) echo "--samples must be normalized, original or none"; exit 1 ;;
esac

if [ -n "$SET" ]; then
    URL="https://github.com/$REPO/releases/download/$SAMPLES_TAG/$ASSET_PREFIX-Samples-$SET.zip"
    TMP="$(mktemp -d)"
    trap 'rm -rf "$TMP"' EXIT
    echo
    echo "Downloading the $SAMPLES samples..."
    if command -v curl >/dev/null; then
        curl -fL --progress-bar -o "$TMP/samples.zip" "$URL"
    else
        wget -q --show-progress -O "$TMP/samples.zip" "$URL"
    fi
    mkdir -p "$DEST"
    # one sample set at a time: the plugin warns about duplicated samples otherwise
    rm -rf "$DEST/Normalized Samples" "$DEST/Original Samples"
    if command -v unzip >/dev/null; then
        unzip -q -o "$TMP/samples.zip" -d "$DEST"
    else
        python3 -m zipfile -e "$TMP/samples.zip" "$DEST"
    fi
    echo "  Samples    -> $DEST"
fi

echo
echo "Done. Rescan plugins in your DAW."
