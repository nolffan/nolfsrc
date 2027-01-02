#!/usr/bin/env bash
# Download Microsoft's C runtime and Windows SDK, which the 64-bit build
# compiles against, into out/winsdk/ (or the directory that NOLFSRC_WINSDK
# names), with xwin. Inside the 64-bit build's container; `make x64-sdk` runs it.
#
# Microsoft's licence terms apply to these files and you must accept them
# yourself: https://go.microsoft.com/fwlink/?LinkId=2086102
# Do not commit or redistribute the files.
#
# Usage: build/x64sdk.sh --accept-license
set -euo pipefail

SDK="${NOLFSRC_WINSDK:-$(cd "$(dirname "$0")/.." && pwd)/out/winsdk}"
if [ "${1:-}" != --accept-license ]; then
    echo "Read Microsoft's licence terms: https://go.microsoft.com/fwlink/?LinkId=2086102" >&2
    echo "If you accept them, run: make x64-sdk ACCEPT_LICENSE=1" >&2
    exit 2
fi
mkdir -p "$SDK"
# Beside the result: xwin moves files from one to the other, which works only
# within one file system.
cache="$(mktemp -d -p "$SDK")"
trap 'rm -rf "$cache"' EXIT
xwin --accept-license --cache-dir "$cache" --arch x86_64 splat --output "$SDK"
echo "== the C runtime and the Windows SDK are in $SDK"
