# Shared by the online-build scripts (see docs/online-build.md). Source it.
#   SSF2T_BUILD  work folder for dependencies, work trees and outputs (default ~/ssf2t-build, no spaces)
#   LLVM_BIN     folder with clang, clang++, ld.lld, lld-link, llvm-rc (default: the distro's LLVM 20)
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
HERE="$ROOT/tools/online-build"
BUILD="${SSF2T_BUILD:-$HOME/ssf2t-build}"
DEPS="$BUILD/deps"
OUT="$BUILD/out"

# The project scripts read the output of readelf and friends: with translated messages their checks pass silently.
export LC_ALL=C.UTF-8

fail() { echo "ERROR: $*" >&2; exit 1; }
need() { local tool; for tool in "$@"; do command -v "$tool" >/dev/null || fail "$tool not found (see docs/online-build.md)"; done; }
sha() { sha256sum "$1" | cut -d' ' -f1; }

# shellcheck source=versions.env
. <(tr -d '\r' < "$HERE/versions.env")

case "$BUILD" in *" "*) fail "SSF2T_BUILD must not contain spaces: $BUILD" ;; esac
case "$BUILD/" in "$ROOT"/*) fail "SSF2T_BUILD must be outside the repository" ;; esac

# CMakePresets.json and the ReXGlue runtime build call clang-20, clang++-20 and ld.lld-20, whatever the distro calls them.
toolchain() {
  if [ -z "${LLVM_BIN:-}" ]; then
    for LLVM_BIN in /usr/lib/llvm$CLANG_MAJOR/bin /usr/lib/llvm-$CLANG_MAJOR/bin; do [ -x "$LLVM_BIN/clang" ] && break; done
  fi
  [ -x "$LLVM_BIN/clang" ] && [ -x "$LLVM_BIN/ld.lld" ] || fail "LLVM $CLANG_MAJOR not found; set LLVM_BIN"
  mkdir -p "$BUILD/shim"
  ln -sfn "$LLVM_BIN/clang" "$BUILD/shim/clang-$CLANG_MAJOR"
  ln -sfn "$LLVM_BIN/clang++" "$BUILD/shim/clang++-$CLANG_MAJOR"
  ln -sfn "$LLVM_BIN/ld.lld" "$BUILD/shim/ld.lld-$CLANG_MAJOR"
  [ -x "$BUILD/venv/bin/cmake" ] || fail "run tools/online-build/setup.sh first"
  PATH="$BUILD/venv/bin:$BUILD/shim:$LLVM_BIN:$PATH"
  export PATH LLVM_BIN
  clang-$CLANG_MAJOR --version | grep -q "version $CLANG_MAJOR\." || fail "$LLVM_BIN is not clang $CLANG_MAJOR"
}

platform() {  # linux|windows
  case "${1:-}" in linux | windows) echo "$1" ;; *) fail "usage: $0 linux|windows" ;; esac
}
