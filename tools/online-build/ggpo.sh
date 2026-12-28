#!/usr/bin/env bash
# Incremental source build of the pinned GGPO release, preserving older SDKs.
#   tools/online-build/ggpo.sh linux|windows     (windows needs windows-sdk.py first)
set -euo pipefail
. "$(dirname "$0")/common.sh"
OS="$(platform "${1:-}")"
toolchain
need git
SOURCE="$DEPS/ggpo-next"
if [ ! -e "$SOURCE/.git" ]; then
  # LF on every host: patches/ggpo is LF (.gitattributes) and git apply needs matching line endings.
  git clone --quiet -c core.autocrlf=false -c core.eol=lf --branch "$GGPO_TAG" --depth 1 "$GGPO_REPO" "$SOURCE"
fi
if ! git -C "$SOURCE" cat-file -e "$GGPO_COMMIT^{commit}" 2>/dev/null; then
  git -C "$SOURCE" fetch --no-tags origin "tag $GGPO_TAG"
fi
[ "$(git -C "$SOURCE" rev-parse "$GGPO_TAG^{commit}")" = "$GGPO_COMMIT" ] || fail "$GGPO_TAG does not match $GGPO_COMMIT"

WORK="$BUILD/ggpo-$OS-$GGPO_TAG"
PATCHED="$BUILD/ggpo-src-$GGPO_TAG"
PREFIX="${GGPO_INSTALL_PREFIX:-$DEPS/ggpo-$OS-$GGPO_TAG}"
mkdir -p "$WORK"
PATCH_HASH="$(cat "$ROOT"/patches/ggpo/*.patch | sha256sum | cut -d' ' -f1)"
if [ ! -e "$PATCHED" ]; then
  git -c core.autocrlf=false -c core.eol=lf -C "$SOURCE" worktree add --detach "$PATCHED" "$GGPO_COMMIT"
  for patch in "$ROOT"/patches/ggpo/*.patch; do
    git -C "$PATCHED" apply --check "$patch" || fail "$(basename "$patch") does not apply"
    git -C "$PATCHED" apply "$patch"
  done
  printf '%s\n' "$PATCH_HASH" > "$PATCHED/.ssf2t-patches"
  git -C "$PATCHED" diff --binary HEAD -- src | sha256sum | cut -d' ' -f1 > "$PATCHED/.ssf2t-source"
fi
[ "$(git -C "$PATCHED" rev-parse HEAD)" = "$GGPO_COMMIT" ] || fail "patched source base changed; preserve and review it"
[ "$(cat "$PATCHED/.ssf2t-patches")" = "$PATCH_HASH" ] || fail "patch set changed; review the existing source stage before rebuilding"
[ "$(git -C "$PATCHED" diff --binary HEAD -- src | sha256sum | cut -d' ' -f1)" = "$(cat "$PATCHED/.ssf2t-source")" ] ||
  fail "patched source contains unrecorded changes; preserve and review it"
grep -qE "MAX_PREDICTION_FRAMES +$GGPO_PREDICTION_FRAMES\b" "$PATCHED/src/lib/ggpo/sync.h" &&
  grep -qE "GGPO_MAX_PREDICTION_FRAMES +$GGPO_PREDICTION_FRAMES\b" "$PATCHED/src/include/ggponet.h" ||
  fail "the prediction window is not $GGPO_PREDICTION_FRAMES frames"

args=(-S "$PATCHED" -B "$WORK/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF
      -DGGPO_BUILD_VECTORWAR=OFF "-DCMAKE_CXX_FLAGS=-fmacro-prefix-map=$PATCHED=ggpo" "-DCMAKE_INSTALL_PREFIX=$PREFIX")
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
cmake "${args[@]}" > "$WORK/configure.log" || { tail -20 "$WORK/configure.log"; fail "configure failed"; }
cmake --build "$WORK/build" > "$WORK/build.log" || { tail -20 "$WORK/build.log"; fail "build failed"; }
cmake --install "$WORK/build" > /dev/null
echo "GGPO-Next $GGPO_TAG + patches/ggpo ($OS): $PREFIX"
