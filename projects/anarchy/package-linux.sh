#!/usr/bin/env bash
set -e

# Output Directories
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

BASE_DIR="$SCRIPT_DIR/packages"
OUTPUT_DIR="$BASE_DIR/linux"
mkdir -p "$BASE_DIR"

if [ -d "$OUTPUT_DIR" ]; then
    echo "Deleting existing output directory..."
    rm -rf "$OUTPUT_DIR"
fi

mkdir -p "$OUTPUT_DIR"
mkdir -p "$OUTPUT_DIR/server"


# Build Client
echo "Building Client..."

"$SCRIPT_DIR/../../boot.sh" \
    -project=anarchy \
    -package=1 \
    -run=0 \
    -toolchain=llvm \
    -gfx=opengl \
    -config=release

echo "Client build finished"

CLIENT_PACKAGE="$SCRIPT_DIR/packages/anarchy-release-x64-llvm-opengl"

echo "Copying client package to output directory..."
cp -r "$CLIENT_PACKAGE/"* "$OUTPUT_DIR/"


# Build Server
echo "Building Server..."

"$SCRIPT_DIR/../../boot.sh" \
    -project=anarchy \
    -package=1 \
    -run=0 \
    -toolchain=llvm \
    -gfx=opengl \
    -config=release-server-headless

echo "Server build finished."

SERVER_PACKAGE="$SCRIPT_DIR/packages/anarchy-release-server-headless-x64-llvm-opengl"
SERVER_EXE="$SERVER_PACKAGE/anarchy"
SERVER_BIN="$SERVER_PACKAGE/anarchy.bin"

echo "Copying and renaming server executable..."
cp "$SERVER_EXE" "$OUTPUT_DIR/server/server-headless"

echo "Copying and renaming server binary..."
cp "$SERVER_BIN" "$OUTPUT_DIR/server/server-headless.bin"


echo
echo "Done!"