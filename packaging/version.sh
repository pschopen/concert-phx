#!/usr/bin/env bash
# Prints the version string of Concert-PHX (e.g. 0.1.0-beta) from CMakeLists.txt.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
v=$(sed -n 's/^project(CONCERTPHX VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")
stage=$(sed -n 's/^set(CONCERTPHX_RELEASE_STAGE "\([^"]*\)").*/\1/p' "$ROOT/CMakeLists.txt")
echo "${v}${stage:+-$stage}"
