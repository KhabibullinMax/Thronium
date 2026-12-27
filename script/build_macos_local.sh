#!/usr/bin/env bash
set -euo pipefail

# Build Thronium.app locally on macOS (supports arm64, amd64, or both from any Mac).
# Usage:
#   ./script/build_macos_local.sh [arm64|amd64|both] [--upload <release-tag>]
#
# Prerequisites (Homebrew):
#   brew install cmake ninja go protobuf

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "Error: this script must be run on macOS." >&2
    exit 1
fi

ARCH_ARG="${1:-$(uname -m | sed 's/x86_64/amd64/')}"
UPLOAD_TAG=""
shift || true
while [[ $# -gt 0 ]]; do
    case "$1" in
        --upload)
            UPLOAD_TAG="${2:?--upload requires a release tag}"
            shift 2
            ;;
        *)
            echo "Unknown argument: $1" >&2
            exit 1
            ;;
    esac
done

case "$ARCH_ARG" in
    arm64) ARCHES=(arm64) ;;
    amd64|x86_64) ARCHES=(amd64) ;;
    both) ARCHES=(arm64 amd64) ;;
    *)
        echo "Usage: $0 [arm64|amd64|both] [--upload <release-tag>]" >&2
        exit 1
        ;;
esac

for tool in cmake ninja go protoc curl tar ditto; do
    command -v "$tool" >/dev/null 2>&1 || {
        echo "Missing required tool: $tool (install with: brew install cmake ninja go protobuf)" >&2
        exit 1
    }
done

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CACHE="$ROOT/.macos-cache"
OUT_DIR="$ROOT/dist/macos"
QT_VERSION="6.12.1_legacy"
OSX_TARGET="13.0"

mkdir -p "$CACHE" "$OUT_DIR"

# 1. Ensure protoc-gen-go plugins are installed
export PATH="$(go env GOPATH)/bin:$PATH"
if ! command -v protoc-gen-go >/dev/null 2>&1; then
    echo "==> Installing protoc-gen-go..."
    go install google.golang.org/protobuf/cmd/protoc-gen-go@v1.36.12
fi
if ! command -v protoc-gen-go-grpc >/dev/null 2>&1; then
    echo "==> Installing protoc-gen-go-grpc..."
    go install google.golang.org/grpc/cmd/protoc-gen-go-grpc@v1.6.2
fi

# 2. Download universal Qt6 for macOS once into .macos-cache/Qt
if [[ ! -x "$CACHE/Qt/bin/macdeployqt" ]]; then
    echo "==> Downloading universal Qt ${QT_VERSION} for macOS..."
    curl -fL "https://github.com/throneproj/buildqt/releases/download/Qt_${QT_VERSION}/Qt_${QT_VERSION}_macos.tar.xz" -o "$CACHE/qt.tar.xz"
    rm -rf "$CACHE/Qt"
    tar xJf "$CACHE/qt.tar.xz" -C "$CACHE"
fi
export PATH="$CACHE/Qt/bin:$PATH"

# 3. Download web dashboard once if missing
if [[ ! -f "$ROOT/res/dashboard/index.html" ]]; then
    echo "==> Downloading sing-box web dashboard..."
    rm -rf "$CACHE/dashboard"
    git clone --depth=1 --branch gh-pages https://github.com/SagerNet/sing-box-dashboard.git "$CACHE/dashboard"
    mkdir -p "$ROOT/res/dashboard"
    cp -R "$CACHE/dashboard/"* "$ROOT/res/dashboard/"
fi

# 4. Download srslist.h
curl -fLso "$CACHE/srslist.h" "https://raw.githubusercontent.com/throneproj/routeprofiles/rule-set/srslist.h"

BUILT_ZIPS=()

for GO_ARCH in "${ARCHES[@]}"; do
    if [[ "$GO_ARCH" == "amd64" ]]; then
        CMAKE_ARCH="x86_64"
    else
        CMAKE_ARCH="arm64"
    fi

    echo ""
    echo "============================================================"
    echo " Building Thronium for macOS (${GO_ARCH} / ${CMAKE_ARCH})"
    echo "============================================================"

    CORE_DEST="$CACHE/core-darwin-${GO_ARCH}"
    BUILD_DIR="$ROOT/build-macos-${GO_ARCH}"
    APP_DEST="$OUT_DIR/darwin-${GO_ARCH}"

    echo "==> [1/4] Building Go core (darwin/${GO_ARCH})..."
    (
        cd "$ROOT"
        DEST="$CORE_DEST" GOOS=darwin GOARCH="$GO_ARCH" ./script/build_go.sh
    )

    VERSION="$(awk '{ sub(/\r$/, "") } /^#### / { print substr($0, 6); exit }' "$ROOT/CHANGELOG.md" | xargs)"

    echo "==> [2/4] Configuring & building Qt6 GUI (${CMAKE_ARCH})..."
    rm -rf "$BUILD_DIR"
    mkdir -p "$BUILD_DIR"
    cp "$CACHE/srslist.h" "$BUILD_DIR/srslist.h"
    cmake -S "$ROOT" -B "$BUILD_DIR" -G Ninja \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DINPUT_VERSION="$VERSION" \
        -DNKR_PACKAGE_MACOS=1 \
        -DCMAKE_OSX_DEPLOYMENT_TARGET="$OSX_TARGET" \
        -DCMAKE_OSX_ARCHITECTURES="$CMAKE_ARCH"
    cmake --build "$BUILD_DIR" -j "$(sysctl -n hw.ncpu)"

    echo "==> [3/4] Assembling & signing Thronium.app..."
    APP="$BUILD_DIR/Thronium.app"
    cp -R "$CORE_DEST/"* "$APP/Contents/MacOS/"
    (cd "$BUILD_DIR" && macdeployqt Thronium.app -verbose=1)
    bash "$ROOT/script/fetch_rulesets.sh" "$APP/Contents/Resources/rule-sets" "$BUILD_DIR/srslist.h"

    # Thin universal Qt frameworks to target architecture
    find "$APP/Contents/Frameworks" "$APP/Contents/PlugIns" -type f | while read -r f; do
        [[ "$(lipo -archs "$f" 2>/dev/null | wc -w)" -gt 1 ]] || continue
        lipo "$f" -thin "$CMAKE_ARCH" -output "$f.thin"
        mv "$f.thin" "$f"
    done

    strip -S "$APP/Contents/MacOS/Thronium" || true
    codesign --force --deep --sign - "$APP"

    rm -rf "$APP_DEST"
    mkdir -p "$APP_DEST"
    mv "$APP" "$APP_DEST/Thronium.app"

    echo "==> [4/4] Packaging zip..."
    VERSION="$(awk '{ sub(/\r$/, "") } /^#### / { print substr($0, 6); exit }' "$ROOT/CHANGELOG.md" | xargs)"
    ZIP_PATH="$OUT_DIR/Thronium-${VERSION}-macos-${GO_ARCH}.zip"
    rm -f "$ZIP_PATH"
    (cd "$APP_DEST" && ditto -c -k --sequesterRsrc --keepParent Thronium.app "$ZIP_PATH")
    rm -rf "$APP_DEST"
    echo "✓ Ready: $ZIP_PATH"
    BUILT_ZIPS+=("$ZIP_PATH")
done

if [[ -n "$UPLOAD_TAG" ]]; then
    command -v gh >/dev/null 2>&1 || { echo "Install GitHub CLI (brew install gh) to upload." >&2; exit 1; }
    UPLOAD_REPO="${GH_REPO:-KhabibullinMax/Thronium}"
    echo "==> Uploading to GitHub Release ${UPLOAD_TAG} (${UPLOAD_REPO})..."
    gh release upload "$UPLOAD_TAG" "${BUILT_ZIPS[@]}" -R "$UPLOAD_REPO" --clobber
fi

echo ""
echo "All done!"
printf '  - %s\n' "${BUILT_ZIPS[@]}"
