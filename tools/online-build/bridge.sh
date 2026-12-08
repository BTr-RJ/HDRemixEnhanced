#!/usr/bin/env bash
# Builds the EOS bridge into $SSF2T_BUILD/out/bridge-<platform>.
#   tools/online-build/bridge.sh linux|windows     (windows needs windows-sdk.py first)
# SSF2T_EOS_SDK_ZIP: Epic's EOS C SDK zip (needs an Epic developer account; not redistributable, never commit it).
set -euo pipefail
. "$(dirname "$0")/common.sh"
OS="$(platform "${1:-}")"
toolchain
need unzip
ZIP="${SSF2T_EOS_SDK_ZIP:-}"
[ -f "$ZIP" ] || fail "set SSF2T_EOS_SDK_ZIP to the EOS C SDK zip"
[ "$(sha "$ZIP")" = "$EOS_SDK_ZIP_SHA256" ] || fail "$ZIP is not the pinned EOS SDK (tools/online-build/versions.env)"
EOS="$DEPS/eos-sdk"
mkdir -p "$EOS"
unzip -q -o "$ZIP" 'SDK/Include/*' SDK/Bin/libEOSSDK-Linux-Shipping.so SDK/Bin/EOSSDK-Win64-Shipping.dll \
  SDK/Bin/x64/xaudio2_9redist.dll SDK/Lib/EOSSDK-Win64-Shipping.lib -d "$EOS"
DEST="$OUT/bridge-$OS"
rm -rf "$DEST"
mkdir -p "$DEST"
common=(-std=c++20 -O2 -Wall -Wextra -Werror -isystem "$EOS/SDK/Include" -I "$ROOT/src"
        "$ROOT/tools/eos-p2p-bridge.cpp" "$ROOT/src/updater/json.cpp")
if [ "$OS" = linux ]; then
  clang++-$CLANG_MAJOR "${common[@]}" -L "$EOS/SDK/Bin" -lEOSSDK-Linux-Shipping -lpthread -Wl,-rpath,'$ORIGIN' \
    -o "$DEST/ssf2t_eos_bridge"
  cp "$EOS/SDK/Bin/libEOSSDK-Linux-Shipping.so" "$DEST/"
  (cd "$DEST" && ./ssf2t_eos_bridge --self-test)
  (cd "$DEST" && sha256sum ssf2t_eos_bridge)
else
  SYS="$DEPS/winsys"
  [ -f "$SYS/overlay.yaml" ] || fail "run tools/online-build/windows-sdk.py first"
  "$LLVM_BIN/clang++" --target=x86_64-pc-windows-msvc -Xmicrosoft-visualc-tools-root "$SYS/VC" \
    -Xmicrosoft-windows-sdk-root "$SYS/Kits/10" -Xmicrosoft-windows-sdk-version "$WINDOWS_SDK_VERSION" \
    -ivfsoverlay "$SYS/overlay.yaml" -DNOMINMAX -DWIN32_LEAN_AND_MEAN -fms-runtime-lib=dll "${common[@]}" \
    "$EOS/SDK/Lib/EOSSDK-Win64-Shipping.lib" -lws2_32 -lwinhttp -fuse-ld=lld "-Wl,/vfsoverlay:$SYS/overlay.yaml" \
    -o "$DEST/eos-p2p-bridge.exe"
  "$LLVM_BIN/clang++" --target=x86_64-pc-windows-msvc -Xmicrosoft-visualc-tools-root "$SYS/VC" \
    -Xmicrosoft-windows-sdk-root "$SYS/Kits/10" -Xmicrosoft-windows-sdk-version "$WINDOWS_SDK_VERSION" \
    -ivfsoverlay "$SYS/overlay.yaml" -DNOMINMAX -DWIN32_LEAN_AND_MEAN -DSSF2T_EOS_GAME_BRIDGE=1 \
    -shared -fms-runtime-lib=dll "${common[@]}" "$EOS/SDK/Lib/EOSSDK-Win64-Shipping.lib" \
    -lws2_32 -lwinhttp -fuse-ld=lld "-Wl,/vfsoverlay:$SYS/overlay.yaml" -o "$DEST/ssf2t-eos-bridge.dll"
  mkdir -p "$DEST/desktop"
  unzip -j "$ZIP" SDK/Tools/EOSBootstrapper.exe SDK/Tools/EpicOnlineServicesInstaller.exe -d "$DEST/desktop"
  printf '%s\r\n' 'ApplicationPath=ssf2t_hd_remix.exe' 'WorkingDirectory=' 'NoOperation=0' 'WaitForExit=1' \
    > "$DEST/desktop/EOSBootstrapper.ini"
  cp "$EOS/SDK/Bin/EOSSDK-Win64-Shipping.dll" "$EOS/SDK/Bin/x64/xaudio2_9redist.dll" "$DEST/"
  cp "$SYS"/redist/{msvcp140,vcruntime140,vcruntime140_1}.dll "$DEST/"
  (cd "$DEST" && sha256sum eos-p2p-bridge.exe)
fi
echo "Bridge ($OS): $DEST"
