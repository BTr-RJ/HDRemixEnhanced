#!/usr/bin/env bash
# GGPO-Next at the pinned commit plus patches/ggpo, as a static library in $SSF2T_BUILD/deps/ggpo-<platform>.
#   tools/online-build/ggpo.sh linux|windows     (windows needs windows-sdk.py first)
set -euo pipefail
. "$(dirname "$0")/common.sh"
OS="$(platform "${1:-}")"
toolchain
need git
SOURCE="$DEPS/ggpo-next"
if [ ! -d "$SOURCE/.git" ]; then
  # LF on every host: patches/ggpo is LF (.gitattributes) and git apply needs matching line endings.
  git clone --quiet -c core.autocrlf=false -c core.eol=lf --branch "$GGPO_TAG" --depth 1 "$GGPO_REPO" "$SOURCE"
fi
[ "$(git -C "$SOURCE" rev-parse HEAD)" = "$GGPO_COMMIT" ] || fail "$SOURCE is not $GGPO_TAG $GGPO_COMMIT"

WORK="$BUILD/ggpo-$OS"
rm -rf "$WORK"
mkdir -p "$WORK"
git clone --quiet -c core.autocrlf=false -c core.eol=lf "$SOURCE" "$WORK/src"
for patch in "$ROOT"/patches/ggpo/*.patch; do
  git -C "$WORK/src" apply --check "$patch" || fail "$(basename "$patch") does not apply (CRLF line endings?)"
  git -C "$WORK/src" apply "$patch"
done
grep -qE "MAX_PREDICTION_FRAMES +$GGPO_PREDICTION_FRAMES\b" "$WORK/src/src/lib/ggpo/sync.h" &&
  grep -qE "GGPO_MAX_PREDICTION_FRAMES +$GGPO_PREDICTION_FRAMES\b" "$WORK/src/src/include/ggponet.h" ||
  fail "the prediction window is not $GGPO_PREDICTION_FRAMES frames"

args=(-S "$WORK/src" -B "$WORK/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF
      -DGGPO_BUILD_VECTORWAR=OFF "-DCMAKE_CXX_FLAGS=-fmacro-prefix-map=$WORK/src=ggpo" "-DCMAKE_INSTALL_PREFIX=$DEPS/ggpo-$OS")
if [ "$OS" = windows ]; then
  export SSF2T_WINSYS="$DEPS/winsys" WINDOWS_SDK_VERSION
  [ -f "$SSF2T_WINSYS/overlay.yaml" ] || fail "run tools/online-build/windows-sdk.py first"
  WRAP="$WORK/cross"
  mkdir -p "$WRAP"
  tr -d '\r' < "$HERE/windows-toolchain.cmake" > "$WRAP/windows-toolchain.cmake"
  tr -d '\r' < "$HERE/winrc" > "$WRAP/winrc"
  chmod +x "$WRAP/winrc"
  args+=("-DCMAKE_TOOLCHAIN_FILE=$WRAP/windows-toolchain.cmake")
else
  args+=("-DCMAKE_C_COMPILER=clang-$CLANG_MAJOR" "-DCMAKE_CXX_COMPILER=clang++-$CLANG_MAJOR")
fi
rm -rf "$DEPS/ggpo-$OS"
cmake "${args[@]}" > "$WORK/configure.log" || { tail -20 "$WORK/configure.log"; fail "configure failed"; }
cmake --build "$WORK/build" > "$WORK/build.log" || { tail -20 "$WORK/build.log"; fail "build failed"; }
cmake --install "$WORK/build" > /dev/null
echo "GGPO-Next $GGPO_TAG + patches/ggpo ($OS): $DEPS/ggpo-$OS"
