#!/usr/bin/env bash
# Concert-PHX - packs the Windows or Linux build into an archive with install notes.
#
#   packaging/make_archive.sh <windows|linux> <version> <artefacts dir> <output dir>
#   e.g. packaging/make_archive.sh linux 0.1.0-beta build/ConcertPHX_artefacts/Release dist
set -euo pipefail

PLATFORM="$1"
VERSION="$2"
ARTEFACTS="$(cd "$3" && pwd)"
mkdir -p "$4"
OUT="$(cd "$4" && pwd)"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
NAME="Concert-PHX-$VERSION-$( [ "$PLATFORM" = windows ] && echo Windows-x64 || echo Linux-x64 )"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
DIR="$WORK/$NAME"
mkdir -p "$DIR"

cp -R "$ARTEFACTS/VST3/Concert-PHX.vst3" "$DIR/"
if [ "$PLATFORM" = windows ]; then
    cp "$ARTEFACTS/Standalone/Concert-PHX.exe" "$DIR/"
    sed "s/@VERSION@/$VERSION/g" "$HERE/windows/INSTALL.txt" > "$DIR/INSTALL.txt"
else
    cp -R "$ARTEFACTS/LV2/Concert-PHX.lv2" "$DIR/"
    cp "$ARTEFACTS/Standalone/Concert-PHX" "$DIR/"
    sed "s/@VERSION@/$VERSION/g" "$HERE/linux/INSTALL.txt" > "$DIR/INSTALL.txt"
fi
cp "$ROOT/LICENSE" "$DIR/LICENSE.txt"
cp "$ROOT/THIRD_PARTY_NOTICES.md" "$DIR/"

cd "$WORK"
if [ "$PLATFORM" = windows ]; then
    cmake -E tar cf "$OUT/$NAME.zip" --format=zip "$NAME"
    echo "built $OUT/$NAME.zip"
else
    tar czf "$OUT/$NAME.tar.gz" "$NAME"
    echo "built $OUT/$NAME.tar.gz"
fi
