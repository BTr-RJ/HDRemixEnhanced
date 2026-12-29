#!/bin/bash
# Run inside Focal. All binary inputs are redistributable tooling or port components.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
sdk="$(realpath "${1:?patched Focal ReXGlue SDK}")"
generator="$(realpath "${2:?Focal ReXGlue CLI}")"
ggpo="$(realpath "${3:?patched Focal GGPO prefix}")"
imgui="$(realpath "${4:?ImGui sources from the pinned SDK}")"
helper="$(realpath "${5:?Focal ssf2t-setup}")"
appimage_tools="$(realpath "${6:?validated AppImage tooling}")"
toolchain="$(realpath "${7:?verified Focal toolchain output}")"
out="$(realpath -m "${8:?release output folder}")"
version="$(sed -nE 's/^project\(ssf2t_hd_remix VERSION ([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "$root/CMakeLists.txt")"
[[ "$version" ]] || exit 1
if [[ -n "${9:-}" ]]; then version="$version-$9"; fi
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-(beta|rc|dev)([0-9]+|\.[0-9]+(\.[0-9]+)*)?)?$ ]] || exit 1
eos_runtime="${10:-}"
live_client="${11:-}"
marquee="${12:-}"
character_tool="$root/tools/release/character_delivery.py"
if [[ "$version" =~ ^0\.(65|70)\.0$ && -n "$live_client" ]]; then
  python3 "$character_tool" review linux
fi

fail() { printf '%s\n' "$*" >&2; exit 1; }
. "$root/tools/linux-policy.sh"
policy_init "$root"
. "$root/tools/linux-work.sh"
[[ "$(getconf GNU_LIBC_VERSION)" == 'glibc 2.31' ]] || fail 'Use the Focal build environment.'
bash "$root/tools/build-patched-rexruntime.sh" --check "$sdk"
runtime="$appimage_tools/runtime-ssf2t-x86_64"
appimagetool="$appimage_tools/appimagetool-$APPIMAGETOOL_VERSION-x86_64.AppImage"
bash "$root/tools/build-appimage-runtime.sh" --check "$runtime"
printf '%s  %s\n' "$APPIMAGETOOL_SHA256" "$appimagetool" | sha256sum -c --status
(cd "$toolchain" && sha256sum -c --status focal-toolchain.tar.gz.sha256)
toolchain_hash="$(cut -d' ' -f1 "$toolchain/focal-toolchain.tar.gz.sha256")"

mkdir -p "$out"
release_tag="v$version"
appimage_suffix="-bootstrap"
if [[ "$version" = 0.50.0 ]]; then
  release_tag=v0.50
  appimage_suffix=""
fi
base="HDRemixEnhanced-$release_tag-linux-x64"
kit="$(mktemp -d "$out/.bootstrap.XXXXXXXX")"
trap 'rm -rf -- "$kit"' EXIT
source="$kit/source"
mkdir -p "$source" "$kit/usr/lib/proot" "$kit/usr/bin" "$kit/usr/share/doc"
for path in CMakeLists.txt LICENSE CREDITS.md recomplauncher.json assets/launcher cmake config packaging \
    patches/rexglue-sdk src tests third_party/trg-launcher third_party/nanosvg tools/codegen.ps1 tools/guest-code.ps1 \
    tools/check-guest-code.sh tools/build-patched-rexruntime.sh tools/check-release-rexruntime.sh tools/linux-policy.sh; do
  rsync -ar --exclude=.git --relative "$root/./$path" "$source/"
done
local_sdk="$source/tools/rexglue/linux-amd64"
mkdir -p "$local_sdk/bin" "$source/tools/appimage" "$source/dependencies/ggpo"
cp -a "$sdk/include" "$sdk/lib" "$sdk/share" "$sdk/rexruntime-patch.txt" "$local_sdk/"
# Drop variants only where a same-family Release binary exists. The SDK exports
# configurations in separate CMake files, so remove those registrations as well.
for library in "$local_sdk/lib/"*; do
  case "$library" in
    *rd.so|*rd.a) release="${library%rd.*}.${library##*.}" ;;
    *d.so|*d.a) release="${library%d.*}.${library##*.}" ;;
    *) continue ;;
  esac
  if [[ -f "$release" && "$release" != "$library" ]]; then rm -f -- "$library"; fi
done
find "$local_sdk" -type f \( -iname '*targets-debug.cmake' -o -iname '*targets-relwithdebinfo.cmake' \) -delete
printf 'Release\n' > "$local_sdk/release-only"
bash "$root/tools/check-release-rexruntime.sh" "$local_sdk" --config Release
install -m755 "$generator" "$local_sdk/bin/rexglue"
patchelf --set-rpath '$ORIGIN/../lib' "$local_sdk/bin/rexglue"
cp -a "$ggpo/include" "$ggpo/lib" "$source/dependencies/ggpo/"
install -m755 "$runtime" "$source/tools/appimage/runtime-ssf2t-x86_64"
install -m755 "$appimagetool" "$source/tools/appimage/appimagetool.AppImage"

if [[ -n "$eos_runtime" ]]; then
  mkdir -p "$source/eos"
  eos_bridge="$eos_runtime/ssf2t_eos_bridge"
  eos_sdk="$eos_runtime/libEOSSDK-Linux-Shipping.so"
  for native in "$eos_bridge" "$eos_sdk"; do
    check_elf_glibc "$native" "$(readelf -V -W "$native" | elf_glibc_text)"
  done
  install -m755 "$eos_bridge" "$source/eos/"
  install -m644 "$eos_sdk" "$source/eos/"
fi
if [[ -n "$live_client" ]]; then
  [[ -n "$eos_runtime" ]] || fail 'Live requires the Linux EOS bridge.'
  python3 - "$live_client" "$source/eos/eos-live-client.json" <<'PY'
import json
import re
import sys

with open(sys.argv[1], encoding='utf-8-sig') as source:
    data = json.load(source)
fields = ('ProductId', 'SandboxId', 'DeploymentId', 'ClientId', 'ClientSecret')
client = {name: data.get(name) for name in fields}
if any(not isinstance(value, str) or not re.fullmatch(r'[!-~]{1,256}', value) for value in client.values()):
    raise SystemExit('Invalid EOS distribution client configuration.')
with open(sys.argv[2], 'w', encoding='utf-8') as target:
    json.dump(client, target)
PY
fi

for item in proot libtalloc2; do dpkg-deb -x "$toolchain/$item.deb" "$kit/.dependencies"; done
install -m755 "$kit/.dependencies/usr/bin/proot" "$kit/usr/bin/proot"
install -m644 "$kit/.dependencies/usr/lib/x86_64-linux-gnu/libtalloc.so.2" "$kit/usr/lib/proot/libtalloc.so.2"
mv "$kit/.dependencies/usr/share/doc/"{proot,libtalloc2} "$kit/usr/share/doc/"
rm -rf "$kit/.dependencies"
install -m755 "$root/tools/online-build/BootstrapRun" "$kit/AppRun"
for script in build-local-linux.sh build-linux-core.sh container-focal.sh; do
  install -m755 "$root/tools/online-build/$script" "$kit/$script"
done
install -m755 "$helper" "$kit/usr/bin/ssf2t-setup"
for library in libstdc++.so.6 libgcc_s.so.1; do
  install -m644 "$(g++-13 -print-file-name="$library")" "$kit/usr/lib/$library"
done
cp /usr/share/doc/libstdc++6/copyright "$kit/usr/share/doc/libstdc++-copyright.txt"

if [[ "$marquee" ]]; then
  install -m755 "$marquee" "$kit/usr/bin/HDRemixEnhanced"
  for lib in librexruntime.so librexgpu-xenos.so; do
    install -m755 "$local_sdk/lib/$lib" "$kit/usr/bin/$lib"
  done
  install -D -m644 "$root/assets/launcher/header-art.png" "$kit/usr/bin/assets/launcher/header-art.png"
  install -m644 "$root/config/ssf2t_hd_remix.toml" "$kit/usr/bin/ssf2t_hd_remix.toml"
  desktop_exec=HDRemixEnhanced
else
  clang++-20 -O2 -std=c++20 -I "$sdk/include" -I "$imgui" -I "$imgui/backends" \
    "$root/tools/online-build/bootstrap-linux-ui.cpp" \
    "$imgui/"{imgui,imgui_draw,imgui_tables,imgui_widgets}.cpp \
    "$imgui/backends/"{imgui_impl_sdl3,imgui_impl_sdlrenderer3}.cpp \
    "$sdk/lib/libSDL3.a" -pthread -ldl -lm -Wl,-rpath,'$ORIGIN/../lib' -o "$kit/usr/bin/hdremix-setup-ui"
  strip --strip-debug "$kit/usr/bin/hdremix-setup-ui"
  desktop_exec=hdremix-setup-ui
fi
cp "$imgui/LICENSE.txt" "$kit/usr/share/doc/ImGui-LICENSE.txt"
for native in "$kit/usr/bin/"* "$local_sdk/bin/rexglue"; do
  [[ -x "$native" && -f "$native" ]] || continue
  check_elf_glibc "$native" "$(readelf -V -W "$native" | elf_glibc_text)"
done

printf '%s\n' "$version" > "$kit/version"
toolchain_asset="$base-toolchain.tar.gz"
toolchain_url="https://github.com/BTr-RJ/HDRemixEnhanced/releases/download/$release_tag/$toolchain_asset"
toolchain_out="$out"
if [[ "$version" != 0.50.0 ]]; then
  toolchain_asset="hdremix-focal-toolchain-$toolchain_hash.tar.gz"
  toolchain_url="https://github.com/BTr-RJ/HDRemixEnhanced-Sources/releases/download/dependencies-linux/$toolchain_asset"
  toolchain_out="$out/dependencies"
  mkdir -p -- "$toolchain_out"
  cp -- "$toolchain/focal-toolchain-files.sha256" "$kit/toolchain-files.sha256"
fi
printf '%s %s %s\n' "$toolchain_hash" "$toolchain_url" \
  "$(stat -c %s "$toolchain/focal-toolchain.tar.gz")" > "$kit/toolchain.lock"
cp "$root/packaging/icons/app-icon-256.png" "$kit/$BIN_NAME.png"
cp "$kit/$BIN_NAME.png" "$kit/.DirIcon"
sed -e 's/^Name=.*/Name=HD Remix Enhanced/' -e "s/^Exec=.*/Exec=$desktop_exec/" \
  "$root/packaging/linux/$APP_ID.desktop" > "$kit/$APP_ID.desktop"

python3 - "$root/recomplauncher.json" "$kit" "$version" <<'PY'
import json
import pathlib
import sys

manifest = json.loads(pathlib.Path(sys.argv[1]).read_text(encoding='utf-8'))
kit = pathlib.Path(sys.argv[2])
version = sys.argv[3]
manifest['prepare'].update(program=['AppRun'], args=[
    '--prepare', '--install={data}', '--game={input:game}', '--title-update={input:update}',
])
manifest['prepare']['done'].append('{data}/runtime/' + version + '.ready')
args = [] if (kit / 'usr/bin/HDRemixEnhanced').is_file() else ['--play', '--install={data}']
manifest['start'].update(program=['AppRun'], args=args)
(kit / 'recomplauncher.json').write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')

for path in kit.rglob('*'):
    if path.is_file():
        with path.open('rb') as stream:
            magic = stream.read(4)
        if (path.suffix.lower() in {'.xex', '.xexp', '.fpg', '.stfs', '.iso', '.apk'} or
                path.name == 'ssf2t_hd_remix' or magic in {b'LIVE', b'PIRS', b'CON ', b'XEX2'}):
            raise SystemExit(f'Original or recompiled game content: {path}')
PY

if [[ "$version" =~ ^0\.(65|70)\.0$ && -n "$live_client" ]]; then
  python3 "$character_tool" stage linux "$kit"
fi
python3 "$root/tools/release/check_linux_scripts.py" --normalize "$kit"
ARCH=x86_64 "$appimagetool" --appimage-extract-and-run --no-appstream --runtime-file "$runtime" \
  "$kit" "$out/$base$appimage_suffix.AppImage"
if [[ -n "$marquee" ]]; then
  validation=()
  if ! command -v unsquashfs >/dev/null; then validation+=(--trusted-build); fi
  mkdir -p "$out/evidencias-linux"
  python3 "$root/tools/release/check_linux_scripts.py" "$out/$base$appimage_suffix.AppImage" \
    "${validation[@]}" --evidence "$out/evidencias-linux/sdk-appimage.json"
fi
if [[ ! -e "$toolchain_out/$toolchain_asset" ]]; then
  ln "$toolchain/focal-toolchain.tar.gz" "$toolchain_out/$toolchain_asset" 2>/dev/null ||
    cp "$toolchain/focal-toolchain.tar.gz" "$toolchain_out/$toolchain_asset"
fi
printf '%s  %s\n' "$toolchain_hash" "$toolchain_out/$toolchain_asset" | sha256sum -c --status
if [[ "$version" = 0.50.0 ]]; then
  (cd "$out" && sha256sum "$base$appimage_suffix.AppImage" "$toolchain_asset" > "$base-bootstrap.sha256")
else
  (cd "$out" && sha256sum "$base$appimage_suffix.AppImage" > "$base-bootstrap.sha256")
  (cd "$toolchain_out" && sha256sum "$toolchain_asset" > "$toolchain_asset.sha256")
fi
