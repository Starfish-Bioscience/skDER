#!/bin/bash
set -e

# Build script for skDER Apptainer container
# Requires: C++ binaries to be compiled first
#
# Usage:
#   ./build-container.sh              # Build only
#   ./build-container.sh --push       # Build and push to GHCR

VERSION="1.4.1"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_DIR="$(dirname "$SCRIPT_DIR")"

# GHCR configuration
GHCR_OWNER="starfish-bioscience"
GHCR_IMAGE="skder"
GHCR_REGISTRY="ghcr.io/${GHCR_OWNER}/${GHCR_IMAGE}"

# Parse arguments
PUSH_TO_GHCR=false
while [[ $# -gt 0 ]]; do
    case $1 in
        --push)
            PUSH_TO_GHCR=true
            shift
            ;;
        *)
            echo "Unknown option: $1"
            echo "Usage: $0 [--push]"
            exit 1
            ;;
    esac
done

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

SIF_FILE="$SCRIPT_DIR/skder_${VERSION}.sif"

echo ""
echo "=== Build complete ==="
echo "Apptainer image: $SIF_FILE"
echo ""
echo "Test the container with:"
echo "  apptainer exec $SIF_FILE skder --version"
echo "  apptainer exec $SIF_FILE skder --help"

# Push to GHCR if requested
if [ "$PUSH_TO_GHCR" = true ]; then
    echo ""
    echo "=== Pushing to GitHub Container Registry ==="
    echo "Registry: $GHCR_REGISTRY:$VERSION"
    echo ""

    # Check if logged in to GHCR
    if ! apptainer remote list | grep -q "ghcr.io"; then
        echo "Not logged in to GHCR. Please login first with:"
        echo "  echo \$GITHUB_TOKEN | apptainer remote login --username YOUR_USERNAME --password-stdin oras://ghcr.io"
        exit 1
    fi

    # Push the image
    apptainer push "$SIF_FILE" "oras://${GHCR_REGISTRY}:${VERSION}"

    # Also tag as latest
    apptainer push "$SIF_FILE" "oras://${GHCR_REGISTRY}:latest"

    echo ""
    echo "=== Push complete ==="
    echo "Image available at:"
    echo "  oras://${GHCR_REGISTRY}:${VERSION}"
    echo "  oras://${GHCR_REGISTRY}:latest"
    echo ""
    echo "Pull with:"
    echo "  apptainer pull oras://${GHCR_REGISTRY}:${VERSION}"
fi
