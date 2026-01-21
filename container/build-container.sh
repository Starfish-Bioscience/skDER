#!/bin/bash
set -e

# Build script for skDER Apptainer container
# Requires: C++ binaries to be compiled first

VERSION="1.4.0"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_DIR="$(dirname "$SCRIPT_DIR")"

echo "=== Building skDER $VERSION container ==="

# Check if C++ binaries exist or compile them
echo ""
echo "=== Checking/Compiling C++ binaries ==="

SKDERCORE_SRC="$REPO_DIR/src/skDER/skDERcore.cpp"
SKDERSUM_SRC="$REPO_DIR/src/skDER/skDERsum.cpp"

if [ ! -f "$SCRIPT_DIR/skDERcore" ] || [ ! -f "$SCRIPT_DIR/skDERsum" ]; then
    echo "Compiling C++ binaries..."
    g++ -O3 -o "$SCRIPT_DIR/skDERcore" "$SKDERCORE_SRC"
    g++ -O3 -o "$SCRIPT_DIR/skDERsum" "$SKDERSUM_SRC"
    echo "C++ binaries compiled successfully"
else
    echo "C++ binaries already exist"
fi

# Create package tarball
echo ""
echo "=== Creating Python package tarball ==="
cd "$REPO_DIR"
tar --exclude='*.pyc' --exclude='__pycache__' --exclude='.git' --exclude='container' \
    --exclude='test_case' --exclude='*.sif' \
    -czf "$SCRIPT_DIR/skder_package.tar.gz" \
    -C "$REPO_DIR/.." "$(basename "$REPO_DIR")" \
    --transform "s/$(basename "$REPO_DIR")/skDER/"

echo ""
echo "=== Building Apptainer image ==="
# Create temporary directory
TMPDIR=$(mktemp -d)
trap "rm -rf $TMPDIR" EXIT

# Copy necessary files to temp directory
cp "$SCRIPT_DIR/skDERcore" "$TMPDIR/"
cp "$SCRIPT_DIR/skDERsum" "$TMPDIR/"
cp "$SCRIPT_DIR/skder.def" "$TMPDIR/"
cp "$SCRIPT_DIR/conda.yml" "$TMPDIR/"
cp "$SCRIPT_DIR/skder_package.tar.gz" "$TMPDIR/"

cd "$TMPDIR"
# Unset APPTAINER_BINDPATH to prevent mounting non-existent paths
unset APPTAINER_BINDPATH
apptainer build --fakeroot "skder_${VERSION}.sif" skder.def

# Move result back
mv "skder_${VERSION}.sif" "$SCRIPT_DIR/"

# Cleanup
rm -f "$SCRIPT_DIR/skder_package.tar.gz"

echo ""
echo "=== Build complete ==="
echo "Apptainer image: $SCRIPT_DIR/skder_${VERSION}.sif"
echo ""
echo "Test the container with:"
echo "  apptainer exec $SCRIPT_DIR/skder_${VERSION}.sif skder --version"
echo "  apptainer exec $SCRIPT_DIR/skder_${VERSION}.sif skder --help"
