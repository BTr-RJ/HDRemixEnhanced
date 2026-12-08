#!/usr/bin/env bash
# Checks the system tools and installs the pinned CMake and Ninja into $SSF2T_BUILD/venv (needs network once).
set -euo pipefail
. "$(dirname "$0")/common.sh"
need python3 git rsync unzip curl sha256sum readelf nm
[ -x "$BUILD/venv/bin/python" ] || python3 -m venv "$BUILD/venv"
"$BUILD/venv/bin/pip" install --quiet --disable-pip-version-check -r "$HERE/requirements.txt"
mkdir -p "$DEPS" "$OUT"
toolchain
echo "clang: $(clang-$CLANG_MAJOR --version | sed -n 1p)"
echo "cmake: $(cmake --version | sed -n 1p) | ninja: $(ninja --version)"
echo "work folder: $BUILD"
