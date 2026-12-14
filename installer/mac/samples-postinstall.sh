#!/bin/bash
# postinstall for the samples package: downloads one sample set into the user's Music folder.
# @...@ values are filled in by build_pkg.sh.
SET="@SET@"
URL="https://github.com/@REPO@/releases/download/@TAG@/@PREFIX@-Samples-$SET.zip"

# The installer runs as root: install for the user who is logged in.
USER_NAME="$(stat -f%Su /dev/console)"
USER_HOME="$(dscl . -read "/Users/$USER_NAME" NFSHomeDirectory | awk '{print $2}')"
DEST="$USER_HOME/Music/@FOLDER@/Samples"

TMP="$(mktemp -d)"
echo "Downloading $URL"
if ! curl -fsSL --retry 3 -o "$TMP/samples.zip" "$URL"; then
    echo "Could not download the samples. Check the internet connection or download them from the release page."
    rm -rf "$TMP"
    exit 1
fi

mkdir -p "$DEST"
# one sample set at a time: the plugin warns about duplicated samples otherwise
rm -rf "$DEST/Normalized Samples" "$DEST/Original Samples"
ditto -x -k "$TMP/samples.zip" "$DEST"
chown -R "$USER_NAME" "$USER_HOME/Music/@FOLDER@"
rm -rf "$TMP"
echo "Samples installed in $DEST"
exit 0
