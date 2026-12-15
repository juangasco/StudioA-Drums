#!/bin/bash
# postinstall for the samples package: moves both sample sets from the staging folder
# to the Music folder of the user who is logged in. @FOLDER@ is filled in by build_pkg.sh.
SRC="/Library/Application Support/GCO Studios/@FOLDER@/Samples"
USER_NAME="$(stat -f%Su /dev/console)"
USER_HOME="$(dscl . -read "/Users/$USER_NAME" NFSHomeDirectory | awk '{print $2}')"
DEST="$USER_HOME/Music/@FOLDER@/Samples"

mkdir -p "$DEST"
for SET in "Normalized Samples" "Original Samples"; do
    if [ -d "$SRC/$SET" ]; then
        rm -rf "${DEST:?}/$SET"
        mv "$SRC/$SET" "$DEST/"
    fi
done
chown -R "$USER_NAME" "$USER_HOME/Music/@FOLDER@"
rm -rf "/Library/Application Support/GCO Studios/@FOLDER@"
rmdir "/Library/Application Support/GCO Studios" 2>/dev/null
echo "Samples installed in $DEST"
exit 0
