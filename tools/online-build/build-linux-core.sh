#!/bin/bash
# Runs inside the pinned Focal toolchain. The caller owns validation and activation.
set -euo pipefail
version="$1"
log=/work/last-build.log
[[ ! -L "$log" ]] || exit 1
if [[ "${HDREMIX_NO_LOG_FILES:-}" == 1 ]]; then
  trap 'echo "Build failed (line $LINENO)."' ERR
else
  exec > >(tee "$log") 2>&1
  trap 'echo "Build failed. See build-cache/linux/last-build.log (line $LINENO)."' ERR
fi
source=/work/source
mkdir -p "$source"
rsync -rlpc --delete --exclude '/generated/' --exclude '/out/' /kit/source/ "$source/"
if [[ "${BOOTSTRAP_PIN:-}" =~ ^[a-f0-9]{64}$ ]]; then
  header="$(mktemp "$source/src/bootstrap_pin.XXXXXXXX")"
  printf '#define HDREMIX_BOOTSTRAP_PIN "%s"\n' "$BOOTSTRAP_PIN" >"$header"
  mv -Tf -- "$header" "$source/src/bootstrap_pin.h"
fi
sdk="$source/tools/rexglue/linux-amd64"
generator="$sdk/bin/rexglue"
generator_sum="$(sha256sum "$generator" | cut -d ' ' -f1)"
force=()
[[ -f /work/generator.sha256 && "$(</work/generator.sha256)" == "$generator_sum" ]] || force=(-Force)
printf 'progress 0.30 Generating recompiled code from your game\n'
/opt/pwsh/pwsh -NoProfile -File "$source/tools/codegen.ps1" -ReXGlue "$generator" -GameDirectory /game \
  -RequireTitleUpdate "${force[@]}"
printf '%s\n' "$generator_sum" >/work/generator.sha256.new
mv -f /work/generator.sha256.new /work/generator.sha256

case "$version" in
  0.50.0|0.51.0|0.52.0|0.53.0|0.54.0|0.55.0|0.60.0|0.60.1|0.61.0|0.62.0|0.63.0|0.63.1|0.64.0|0.65.0|0.70.0|*-beta*|*-rc*) channel=beta ;;
  *-dev*) channel=dev ;;
  *) channel=stable ;;
esac
build=/work/cmake
configure=()
if [[ -f "$build/CMakeCache.txt" ]] &&
   ! (grep -Fxq "CMAKE_CACHEFILE_DIR:INTERNAL=$build" "$build/CMakeCache.txt" &&
      grep -Fxq "CMAKE_HOME_DIRECTORY:INTERNAL=$source" "$build/CMakeCache.txt" &&
      grep -Fxq 'CMAKE_GENERATOR:INTERNAL=Ninja' "$build/CMakeCache.txt"); then
  echo 'Refreshing incompatible CMake configuration (keeping game, tools and generated code).'
  configure=(--fresh)
fi
eos_channel=dev
eos_config=
if [[ -f "$source/eos/eos-live-client.json" ]]; then
  eos_channel=live
  eos_config="$source/eos/eos-live-client.json"
fi
printf 'progress 0.47 Configuring the incremental build\n'
cmake "${configure[@]}" -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-20 \
  -DCMAKE_CXX_COMPILER=clang++-20 -DSSF2T_TITLE_UPDATE_IMAGE=ON -DSSF2T_REQUIRE_TITLE_UPDATE=ON \
  -DSSF2T_GGPO_SYNCTEST=ON "-DGGPO_DIR=$source/dependencies/ggpo/lib/cmake/GGPO" \
  "-DSSF2T_UPDATE_CHANNEL=$channel" "-DSSF2T_EOS_CHANNEL=$eos_channel" "-DSSF2T_EOS_CONFIG_LIVE=$eos_config"
jobs="$(nproc)"
memory_jobs="$(awk '/^MemAvailable:/ { n=int($2/1572864); print (n>0?n:1); exit }' /proc/meminfo)"
(( jobs <= memory_jobs )) || jobs="$memory_jobs"
(( jobs <= 6 )) || jobs=6
cmake --build "$build" --parallel "$jobs" --target ssf2t_hd_remix | awk '
  /^\[[0-9]+\/[0-9]+\]/ {
    split(substr($1,2), n, /[/\]]/)
    if (n[2] > 0) printf "progress %.3f Compiling HD Remix Enhanced\n", 0.48 + 0.41*n[1]/n[2]
  }
  { print; fflush() }
'

printf 'progress 0.90 Packaging the local runtime\n'
fail() { printf '%s\n' "$*" >&2; exit 1; }
. "$source/tools/linux-policy.sh"
policy_init "$source"
stage_appdir /stage/AppDir "$build" /stage/symbols "$source" local
if [[ -x "$source/eos/ssf2t_eos_bridge" ]]; then
  install -d /stage/AppDir/usr/bin/eos
  install -m755 "$source/eos/ssf2t_eos_bridge" /stage/AppDir/usr/bin/eos/
  install -m644 "$source/eos/libEOSSDK-Linux-Shipping.so" /stage/AppDir/usr/bin/eos/
fi
printf '%s\n' "$version" > /stage/AppDir/hdremix-local-build
HDREMIX_LOCAL_APPDIR=1 scan_appdir /stage/AppDir 'local AppDir' /work /kit /stage
tool="$source/tools/appimage/appimagetool.AppImage"
runtime="$source/tools/appimage/runtime-ssf2t-x86_64"
ARCH=x86_64 "$tool" --appimage-extract-and-run --no-appstream --runtime-file "$runtime" \
  /stage/AppDir /stage/HDRemixEnhanced.AppImage
