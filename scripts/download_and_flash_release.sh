#!/bin/bash

# Script to download factory app from GitHub releases and flash to ESP32
# Usage: ./download_and_flash_release.sh [OPTIONS] [VERSION]
# Options:
#   -p, --port PORT         Serial port (default: /dev/ttyUSB0)
#   -r, --hard-reset        Perform hard reset and erase NVS partition
#   -f, --force-download    Force download even if version already exists
#   -h, --help              Show this help
# If VERSION is not specified, uses the latest published release

set -eo pipefail

REPO="phofmeier/EbbFlowControl"
DEFAULT_PORT="/dev/ttyUSB0"

# Parse arguments
PORT="$DEFAULT_PORT"
HARD_RESET=false
FORCE_DOWNLOAD=false
DOWNLOAD_DIR=$(pwd)/downloads
VERSION=""

while [[ $# -gt 0 ]]; do
    case $1 in
        -p|--port)
            PORT="$2"
            shift 2
            ;;
        -r|--hard-reset)
            HARD_RESET=true
            shift
            ;;
        -f|--force-download)
            FORCE_DOWNLOAD=true
            shift
            ;;
        -h|--help)
            echo "Usage: $0 [OPTIONS] [VERSION]"
            echo "Download and flash factory app from GitHub releases"
            echo ""
            echo "Options:"
            echo "  -p, --port PORT         Serial port (default: $DEFAULT_PORT)"
            echo "  -r, --hard-reset        Perform hard reset and erase NVS partition"
            echo "  -f, --force-download    Force download even if version already exists"
            echo "  -h, --help              Show this help"
            echo ""
            echo "If VERSION is not specified, uses the latest published release"
            exit 0
            ;;
        *)
            if [ -z "$VERSION" ]; then
                VERSION="$1"
            else
                echo "Unknown option: $1"
                echo "Use -h for help"
                exit 1
            fi
            shift
            ;;
    esac
done

mkdir -p "$DOWNLOAD_DIR"
WORK_DIR=$(mktemp -d "$DOWNLOAD_DIR/.factory.XXXXXX")
trap 'rm -rf -- "$WORK_DIR"' EXIT

fetch_release() {
    local endpoint=latest
    if [[ -n "$1" && "$1" != latest ]]; then
        endpoint="tags/$(python -c 'import sys, urllib.parse; print(urllib.parse.quote(sys.argv[1], safe=""))' "$1")"
    fi
    curl --silent --show-error --location --output "$WORK_DIR/release.json" \
        --write-out '%{http_code}' "https://api.github.com/repos/$REPO/releases/$endpoint"
}

STATUS=$(fetch_release "$VERSION")
if [[ "$STATUS" == 404 && -n "$VERSION" && "$VERSION" != v && "$VERSION" != latest ]]; then
    if [[ "$VERSION" == v* ]]; then
        STATUS=$(fetch_release "${VERSION#v}")
    else
        STATUS=$(fetch_release "v$VERSION")
    fi
fi
if [[ "$STATUS" != 200 ]]; then
    echo "Could not resolve GitHub release ${VERSION:-latest} (HTTP $STATUS)." >&2
    exit 1
fi

RELEASE=$(python - "$WORK_DIR/release.json" <<'PY'
import json
import sys

with open(sys.argv[1]) as metadata:
    release = json.load(metadata)

for asset in release["assets"]:
    if asset["name"] == "FactoryBuildFiles.zip":
        print(release["tag_name"], int(asset["id"]), asset["browser_download_url"], sep="\t")
        break
else:
    sys.exit("The GitHub release has no FactoryBuildFiles.zip asset.")
PY
)
IFS=$'\t' read -r VERSION ASSET_ID DOWNLOAD_URL <<< "$RELEASE"

echo "Using version: $VERSION"
echo "Serial port: $PORT"

ZIP_PATH="$DOWNLOAD_DIR/FactoryBuildFiles-$ASSET_ID.zip"
EXTRACT_DIR="$WORK_DIR/extracted"
if [[ "$FORCE_DOWNLOAD" == true || ! -f "$ZIP_PATH" ]]; then
    echo "Downloading from: $DOWNLOAD_URL"
    curl --fail --silent --show-error --location --output "$WORK_DIR/factory.zip" "$DOWNLOAD_URL"
    ARCHIVE="$WORK_DIR/factory.zip"
else
    echo "Using cached factory archive for $VERSION."
    ARCHIVE="$ZIP_PATH"
fi

unzip -q "$ARCHIVE" -d "$EXTRACT_DIR"
cd "$EXTRACT_DIR/build_factory"
if ! awk 'NR > 1 && NF {print $2}' flash_project_args |
    {
        count=0
        while IFS= read -r binary; do
            if [[ ! -f "$binary" ]]; then
                echo "Factory archive is missing $binary." >&2
                exit 1
            fi
            count=$((count + 1))
        done
        [[ "$count" -gt 0 ]]
    }; then
    echo "Factory archive has invalid flash arguments." >&2
    exit 1
fi
if [[ "$ARCHIVE" != "$ZIP_PATH" ]]; then
    mv -f -- "$ARCHIVE" "$ZIP_PATH"
fi

# Flash all components
echo "Flashing to ESP32..."

if [ "$HARD_RESET" = true ]; then
    echo "Performing hard reset and erasing NVS partition..."
    python -m esptool --chip esp32 --port "$PORT" erase_flash || {
        echo "Failed to erase flash!"
        # move back to original directory
        cd - >/dev/null 2>&1
        exit 1
    }
    echo "Flash erased."
fi

python -m esptool --chip esp32 --port "$PORT" -b 460800 --before default_reset --after hard_reset write_flash @"flash_project_args" || {
    echo "Flashing failed!"
    # move back to original directory
    cd - >/dev/null 2>&1
    exit 1
}
echo "Flash complete!"

echo "Factory app $VERSION flashed successfully to $PORT."
# move back to original directory
cd - >/dev/null 2>&1
exit 0
