#!/usr/bin/env bash
# Builds the online game (TU023, GGPO driver) in a work copy under $SSF2T_BUILD; the repository is not written to.
#   tools/online-build/game.sh linux
#   tools/online-build/game.sh windows        cross build from Linux
# Inputs that are not in Git (docs/online-build.md):
#   SSF2T_GENERATED     folder with base/ and tu/ written by tools/codegen.ps1 (default: <repository>/generated)
#   SSF2T_WIN_SDK       windows only: tools/rexglue/win-amd64 with the patched runtime, built on Windows
#   SSF2T_REXGLUE_ZIP   linux, optional: an already downloaded rexglue-sdk-<version>-linux-amd64.zip
#   SSF2T_ALLOW_NEWER_GLIBC=1  linux: build for this PC only, on a system with glibc newer than the project baseline
set -euo pipefail
. "$(dirname "$0")/common.sh"
OS="$(platform "${1:-}")"
toolchain
need rsync unzip curl
GEN="${SSF2T_GENERATED:-$ROOT/generated}"
[ -d "$GEN/base" ] && [ -d "$GEN/tu" ] || fail "generated code not found in $GEN (set SSF2T_GENERATED)"
GGPO_DIR="${GGPO_INSTALL_PREFIX:-$DEPS/ggpo-$OS-$GGPO_TAG}/lib/cmake/GGPO"
[ -d "$GGPO_DIR" ] || fail "run tools/online-build/ggpo.sh $OS first"
. <(tr -d '\r' < "$ROOT/patches/rexglue-sdk/baseline.env")

WORK="$BUILD/work-$OS"
. <(tr -d '\r' < "$ROOT/tools/linux-work.sh")
[ -L "$WORK/generated" ] && rm "$WORK/generated"
sync_sources "$ROOT" "$WORK"
[ -L "$WORK/generated" ] && rm "$WORK/generated"
mkdir -p "$WORK/generated"
rsync -a --delete "$GEN/" "$WORK/generated/"
# A Windows checkout has CRLF text; build and test from LF, keeping the dates so that nothing rebuilds for it.
find "$WORK" \( -path "$WORK/out" -o -path "$WORK/generated" -o -path "$WORK/tools/rexglue" \) -prune -o -type f \
  \( -name '*.cpp' -o -name '*.h' -o -name '*.sh' -o -name '*.txt' -o -name '*.cmake' -o -name '*.py' -o -name '*.toml' \
     -o -name '*.md' -o -name '*.ps1' -o -name '*.json' -o -name '*.java' -o -name '*.cmd' -o -name '*.patch' \
     -o -name '*.in' -o -name '*.env' -o -name winrc \) -print0 |
  { xargs -0 -r grep -lZ $'\r' || true; } |
  while IFS= read -r -d '' file; do
    date="$(stat -c %y "$file")"
    sed -i 's/\r$//' "$file"
    touch -d "$date" "$file"
  done
bash "$WORK/tools/check-guest-code.sh" "$WORK" --all || fail "the generated code does not match config/guest"

configure=(-DSSF2T_TITLE_UPDATE_IMAGE=ON -DSSF2T_GGPO_SYNCTEST=ON "-DGGPO_DIR=$GGPO_DIR")
if [ "$OS" = linux ]; then
  SDK="$WORK/tools/rexglue/linux-amd64"
  if [ ! -f "$SDK/lib/cmake/rexglue/rexglueConfigVersion.cmake" ]; then
    ZIP="${SSF2T_REXGLUE_ZIP:-$DEPS/rexglue-sdk-$SDK_VERSION-linux-amd64.zip}"
    [ -f "$ZIP" ] || download "https://github.com/rexglue/rexglue-sdk/releases/download/v$SDK_VERSION/rexglue-sdk-$SDK_VERSION-linux-amd64.zip" \
      "$ZIP" "${SDK_LINUX_ZIP_SHA256,,}"
    [ "$(sha "$ZIP")" = "${SDK_LINUX_ZIP_SHA256,,}" ] || fail "$ZIP does not match its pinned SHA-256"
    mkdir -p "$WORK/tools/rexglue"
    unzip -q -o "$ZIP" -d "$WORK/tools/rexglue"
  fi
  # The project baseline (tools/build-patched-rexruntime.sh) is what a release must run on. A newer system cannot meet
  # it; the explicit opt-in raises the limit in the work copy only, and the result is not for distribution.
  limit="$(sed -n 's/^MAX_GLIBC=//p' "$WORK/tools/build-patched-rexruntime.sh")"
  host="$(getconf GNU_LIBC_VERSION | cut -d' ' -f2)"
  [ -n "$limit" ] || fail "MAX_GLIBC not found in tools/build-patched-rexruntime.sh"
  if [ "$(printf '%s\n%s\n' "$limit" "$host" | sort -V | tail -1)" != "$limit" ]; then
    [ "${SSF2T_ALLOW_NEWER_GLIBC:-}" = 1 ] || fail "this system has glibc $host and the baseline is $limit: build on Ubuntu 20.04, or set SSF2T_ALLOW_NEWER_GLIBC=1 for a build that only runs on systems like this one"
    sed -i "s/^MAX_GLIBC=.*/MAX_GLIBC=$host/" "$WORK/tools/build-patched-rexruntime.sh"
    echo "NOTE: local build for glibc $host (project baseline $limit); do not distribute these Linux binaries"
  fi
  # Fetches the pinned ReXGlue source (network, first time) and builds the runtime and GPU plugin with the patches.
  bash "$WORK/tools/build-patched-rexruntime.sh" "$SDK" "$DEPS/rexglue-sdk-src"
  BIN="$WORK/out/build/linux-amd64-release"
  cd "$WORK"
  cmake --preset linux-amd64-release "${configure[@]}" > "$BUILD/configure-linux.log" ||
    { tail -30 "$BUILD/configure-linux.log"; fail "configure failed"; }
  files=(ssf2t_hd_remix librexruntime.so librexgpu-xenos.so ssf2t_hd_remix.toml)
else
  export SSF2T_WINSYS="$DEPS/winsys" WINDOWS_SDK_VERSION
  [ -f "$SSF2T_WINSYS/overlay.yaml" ] || fail "run tools/online-build/windows-sdk.py first"
  [ -n "${SSF2T_WIN_SDK:-}" ] && [ -f "$SSF2T_WIN_SDK/rexruntime-patch.txt" ] ||
    fail "set SSF2T_WIN_SDK to a patched tools/rexglue/win-amd64 built on Windows"
  SDK="$WORK/tools/rexglue/win-amd64"
  mkdir -p "$SDK"
  rsync -a --delete "$SSF2T_WIN_SDK/" "$SDK/"
  # The PowerShell runtime check needs Windows; these three checks stand in for it: the files are the stamped ones,
  # they come from the pinned ReXGlue commit, and they were built with exactly this tree's Windows patches.
  stamp="$(tr -d '\r' < "$SDK/rexruntime-patch.txt")"
  (cd "$SDK" && grep -E '^[0-9a-f]{64}  ' <<< "$stamp" | sha256sum -c --quiet) || fail "Windows SDK files do not match their stamp"
  grep -qx "sdk_commit=$SDK_COMMIT" <<< "$stamp" || fail "Windows SDK was not built from ReXGlue $SDK_COMMIT"
  set_text="$(cd "$WORK/patches/rexglue-sdk" && ls -- *.patch | grep -v '\.linux\.patch$' | LC_ALL=C sort |
    while read -r name; do echo "$name $(sha "$name")"; done)"
  set_sha="$(printf '%s' "$set_text" | sha256sum | cut -d' ' -f1)"
  grep -qx "patch_sha256=$set_sha" <<< "$stamp" || fail "Windows SDK was built with other patches than this tree's"
  BIN="$WORK/out/build/win-amd64-release"
  cd "$WORK"
  chmod +x tools/online-build/winrc
  cmake -S . -B "$BIN" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_TOOLCHAIN_FILE=$WORK/tools/online-build/windows-toolchain.cmake" \
    "-DSSF2T_WINDOWS_POWERSHELL=$(command -v true)" "${configure[@]}" > "$BUILD/configure-windows.log" ||
    { tail -30 "$BUILD/configure-windows.log"; fail "configure failed"; }
  files=(ssf2t_hd_remix.exe rexruntime.dll rexgpu-xenos.dll ssf2t_hd_remix.toml)
fi
cmake --build "$BIN" --target ssf2t_hd_remix ssf2t_rexglue_staging

DEST="$OUT/game-$OS"
rm -rf "$DEST"
mkdir -p "$DEST"
for file in "${files[@]}"; do cp "$BIN/$file" "$DEST/"; done
cp -r "$BIN/assets" "$DEST/assets"
if [ "$OS" = windows ]; then
  cp "$SSF2T_WINSYS"/redist/{msvcp140,msvcp140_1,msvcp140_2,msvcp140_atomic_wait,msvcp140_codecvt_ids,vcruntime140,vcruntime140_1,concrt140}.dll "$DEST/"
fi
echo "Game ($OS): $DEST"
(cd "$DEST" && sha256sum "${files[@]:0:3}")
