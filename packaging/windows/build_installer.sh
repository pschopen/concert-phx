#!/usr/bin/env bash
# Concert-PHX - builds the Windows installer with Inno Setup 6 (run in Git Bash on Windows).
#
#   packaging/windows/build_installer.sh <version> <artefacts dir> <output dir>
#   e.g. packaging/windows/build_installer.sh 0.1.0-beta build/ConcertPHX_artefacts/Release dist
set -euo pipefail

VERSION="$1"
ARTEFACTS="$(cd "$2" && pwd)"
mkdir -p "$3"
OUT="$(cd "$3" && pwd)"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"

ISCC="${ISCC:-}"
if [ -z "$ISCC" ]; then
    for c in "/c/Program Files (x86)/Inno Setup 6/ISCC.exe" "/c/Program Files/Inno Setup 6/ISCC.exe"; do
        [ -x "$c" ] && ISCC="$c" && break
    done
fi
[ -n "$ISCC" ] || { echo "Inno Setup 6 (ISCC.exe) not found; set ISCC" >&2; exit 1; }

# Inno Setup wants Windows paths; MSYS must not rewrite the /D and /O switches
MSYS2_ARG_CONV_EXCL='*' "$ISCC" \
    "/DVersion=$VERSION" "/DNumVersion=${VERSION%%-*}" \
    "/DArtefacts=$(cygpath -w "$ARTEFACTS")" "/DRoot=$(cygpath -w "$ROOT")" \
    "/O$(cygpath -w "$OUT")" "$(cygpath -w "$HERE/ConcertPHX.iss")"
echo "built $OUT/Concert-PHX-$VERSION-Windows-x64-Setup.exe"
