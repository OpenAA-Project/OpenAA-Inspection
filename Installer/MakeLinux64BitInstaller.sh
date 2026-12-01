#!/usr/bin/env bash
set -euo pipefail

BASE_DIR="/home/megatrade"
STAGE_DIR="$BASE_DIR/OpenAA-Installer"
INSPECTION_DIR="$BASE_DIR/OpenAA-Inspection"
INSTALLER_DIR="$INSPECTION_DIR/Installer"
PKG_DATA_DIR="$INSTALLER_DIR/packages/com.opensource.openaa/data"
QTIFW_DIR="$HOME/Qt/Tools/QtInstallerFramework/4.11"
COMPAT_LIB_DIR="$QTIFW_DIR/compat_lib"
OUTPUT_INSTALLER="OpenAA_InstallerLinux64.run"

step() {
    echo ""
    echo "============================================================"
    echo "[$1/16] $2"
    echo "============================================================"
}

# 1
step 1 "Changing directory to /home/megatrade/"
cd "$BASE_DIR"

# 2
step 2 "Creating working directory OpenAA-Installer"
mkdir -p "$STAGE_DIR"

# 3
step 3 "Removing OpenAA-Installer/Installer directory"
rm -rf "$STAGE_DIR/Installer"

# 4
step 4 "Removing unnecessary packages directories"
rm -rf "$PKG_DATA_DIR/packages"
rm -rf "$STAGE_DIR/packages"

# 5
step 5 "Changing directory to /home/megatrade/OpenAA-Installer"
cd "$STAGE_DIR"

# 6
step 6 "Collecting built binaries and JSON files from OpenAA-Inspection"
DEST="$PWD"
(
    cd "$INSPECTION_DIR"
    find . -path "./Installer" -prune \
        -o -type d -name "build" -prune \
        -o -xtype f -name "*.json" -exec cp -f -d --parents -t "$DEST" {} + \
        -o -xtype f ! -name "*.o" ! -name "*.a" -exec file -L {} + | \
        sed -n 's/:[[:space:]]*ELF .*\(executable\|shared object\).*//p' | \
        tr '\n' '\0' | \
        xargs -0 -r cp -f -d --parents -t "$DEST"
)

# 7
step 7 "Removing collected OpenAA-Installer/Installer directory"
rm -rf "$STAGE_DIR/Installer"

# 8
step 8 "Removing collected unnecessary packages directories"
rm -rf "$PKG_DATA_DIR/packages"
rm -rf "$STAGE_DIR/packages"

# 9
step 9 "Changing directory to /home/megatrade/OpenAA-Installer"
cd "$STAGE_DIR"

# 10
step 10 "Creating compatibility library directory for Qt Installer Framework"
mkdir -p "$COMPAT_LIB_DIR"

# 11
step 11 "Creating compatibility symlink for libtiff.so.5 (if libtiff.so.6 exists)"
if [ -e /usr/lib/x86_64-linux-gnu/libtiff.so.6 ]; then
    ln -sf /usr/lib/x86_64-linux-gnu/libtiff.so.6 "$COMPAT_LIB_DIR/libtiff.so.5"
else
    rm -f "$COMPAT_LIB_DIR/libtiff.so.5"
fi

# 12
step 12 "Creating compatibility symlink for libwebp.so.6 (if libwebp.so.7 exists)"
if [ -e /usr/lib/x86_64-linux-gnu/libwebp.so.7 ]; then
    ln -sf /usr/lib/x86_64-linux-gnu/libwebp.so.7 "$COMPAT_LIB_DIR/libwebp.so.6"
else
    rm -f "$COMPAT_LIB_DIR/libwebp.so.6"
fi

# 13
step 13 "Moving all collected files and subdirectories into data directory (overwrite)"
mkdir -p "$PKG_DATA_DIR"
(
    cd "$STAGE_DIR"
    find . -mindepth 1 -type d -exec sh -c 'dst="$1"; shift; for d in "$@"; do mkdir -p "$dst/$d"; done' _ "$PKG_DATA_DIR" {} +
    find . -mindepth 1 ! -type d -exec sh -c 'dst="$1"; shift; for f in "$@"; do mv -f "$f" "$dst/$f"; done' _ "$PKG_DATA_DIR" {} +
)
find "$STAGE_DIR" -mindepth 1 -delete

# 14
step 14 "Removing data/Installer directory"
rm -rf "$PKG_DATA_DIR/Installer"

# 15
step 15 "Changing directory to /home/megatrade/OpenAA-Inspection/Installer"
cd "$INSTALLER_DIR"

# 16
step 16 "Building offline installer $OUTPUT_INSTALLER"
"$QTIFW_DIR/bin/binarycreator" \
    --offline-only -c config/config.xml -p packages "$OUTPUT_INSTALLER"

echo ""
echo "============================================================"
echo "Done: $INSTALLER_DIR/$OUTPUT_INSTALLER"
echo "============================================================"
