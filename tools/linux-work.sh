#!/usr/bin/env bash
# The Linux work tree that tools/test.sh builds in, on the Linux filesystem (a Windows drive under /mnt is slow and
# its files all look executable). Source it after defining fail(); nothing runs until a function is called.
#
#   sync_sources ROOT WORK    copy the repository into WORK (the game files stay in ROOT and are linked)
#   ensure_sdk ROOT WORK      the extracted ReXGlue SDK in WORK, with the runtime and GPU plugin built from the patches
#   ensure_appimage_tools ROOT WORK   sets APPIMAGETOOL and APPIMAGE_RUNTIME (pinned appimagetool, patched runtime)

APPIMAGETOOL_VERSION=1.9.1
APPIMAGETOOL_SHA256=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0

sync_sources() {
  local root="$1" work="$2"
  command -v rsync >/dev/null || fail "rsync not found"
  mkdir -p "$work"
  rsync -a --delete --exclude .git --exclude node_modules --exclude /.claude \
    --exclude /out --exclude /AppDir --exclude /rexglue-sdk-src --exclude /appimage-runtime \
    --exclude /tools/rexglue --exclude /tools/appimage --exclude /tools/node \
    --exclude /game --exclude /dist --exclude /build --exclude /build-release "$root/" "$work/"
  # Fixtures stay where they are: the real game images are read in place, never copied.
  [ -L "$work/game" ] || rm -rf "$work/game"
  ln -sfn "$root/game" "$work/game"
}

ensure_sdk() {
  local root="$1" work="$2" baseline="$1/patches/rexglue-sdk/baseline.env" version sha zip sdk="$2/tools/rexglue/linux-amd64"
  version="$(sed -n 's|^SDK_VERSION=||p' "$baseline" | tr -d '\r')"
  sha="$(sed -n 's|^SDK_LINUX_ZIP_SHA256=||p' "$baseline" | tr -d '\r' | tr 'A-F' 'a-f')"
  if [ ! -f "$sdk/lib/cmake/rexglue/rexglueConfigVersion.cmake" ]; then
    zip="$root/tools/rexglue/rexglue-sdk-$version-linux-amd64.zip"
    [ -f "$zip" ] || fail "missing $zip (tools/codegen.ps1 downloads it)"
    echo "$sha  $zip" | sha256sum -c --status - || fail "$zip does not match its pinned SHA-256"
    mkdir -p "$work/tools/rexglue"
    rm -rf "$sdk"
    unzip -q -o "$zip" -d "$work/tools/rexglue" || fail "cannot extract $zip"
  fi
  grep -qF "set(PACKAGE_VERSION \"$version\")" "$sdk/lib/cmake/rexglue/rexglueConfigVersion.cmake" ||
    fail "$sdk is not ReXGlue $version"
  if ! bash "$work/tools/build-patched-rexruntime.sh" --check "$sdk" >/dev/null 2>&1; then
    echo "== Building the patched ReXGlue runtime and GPU plugin (needs git and network the first time)"
    bash "$work/tools/build-patched-rexruntime.sh" "$sdk" "$work/rexglue-sdk-src" ||
      fail "the patched ReXGlue runtime could not be built"
  fi
  bash "$work/tools/build-patched-rexruntime.sh" --check "$sdk" >/dev/null || fail "the patched ReXGlue runtime check failed"
}

download() {  # url file sha256
  if [ ! -f "$2" ] || ! echo "$3  $2" | sha256sum -c --status -; then
    rm -f "$2"
    if command -v wget >/dev/null; then wget -q -O "$2" "$1"; else curl -fsSL -o "$2" "$1"; fi
  fi
  echo "$3  $2" | sha256sum -c --status - || fail "$2 does not match its pinned SHA-256"
}

ensure_appimage_tools() {
  local root="$1" work="$2" tools="$2/tools/appimage"
  mkdir -p "$tools"
  APPIMAGETOOL="$tools/appimagetool-$APPIMAGETOOL_VERSION-x86_64.AppImage"
  APPIMAGE_RUNTIME="$tools/runtime-ssf2t-x86_64"
  download "https://github.com/AppImage/appimagetool/releases/download/$APPIMAGETOOL_VERSION/appimagetool-x86_64.AppImage" \
    "$APPIMAGETOOL" "$APPIMAGETOOL_SHA256"
  bash "$root/tools/build-appimage-runtime.sh" "$APPIMAGE_RUNTIME" "$work/appimage-runtime" ||
    fail "the patched AppImage runtime could not be built (tools/build-appimage-runtime.sh needs root and network the first time)"
  chmod +x "$APPIMAGETOOL"
}
