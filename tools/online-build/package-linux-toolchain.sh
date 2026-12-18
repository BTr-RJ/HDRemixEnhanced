#!/bin/bash
# Assemble the relocatable toolchain inside the existing clean Focal build environment.
set -euo pipefail
out="$(realpath -m -- "${1:?output directory}")"
[[ "$(getconf GNU_LIBC_VERSION)" == 'glibc 2.31' ]] || { echo 'Use the Focal build environment.' >&2; exit 1; }
mkdir -p -- "$out"

pwsh_version=7.4.22
pwsh_sha=9de443bef974f219c98a33b0f4096aace7f30b42188f37a1b14c5da7e82c8a6a
download() {
  local url="$1" file="$2" sha="$3"
  if ! printf '%s  %s\n' "$sha" "$file" | sha256sum -c --status 2>/dev/null; then
    curl -fLsS --proto '=https' --proto-redir '=https' -o "$file.partial" "$url"
    printf '%s  %s\n' "$sha" "$file.partial" | sha256sum -c --status
    mv -f "$file.partial" "$file"
  fi
}
pwsh="powershell-$pwsh_version-linux-x64.tar.gz"
download "https://github.com/PowerShell/PowerShell/releases/download/v$pwsh_version/$pwsh" "$out/$pwsh" "$pwsh_sha"

parts="$(mktemp -d)"
trap 'rm -rf -- "$parts"' EXIT
mkdir -p "$parts/opt/pwsh" "$parts/dev" "$parts/proc" "$parts/work" "$parts/kit" "$parts/stage" "$parts/game" "$parts/tmp"
tar -xzf "$out/$pwsh" -C "$parts/opt/pwsh"
chmod 755 "$parts/opt/pwsh/pwsh"
"$parts/opt/pwsh/pwsh" -NoProfile -Command '$PSVersionTable.PSVersion.ToString()' | grep -Fx "$pwsh_version"
dpkg-query -W -f='${binary:Package}\t${Version}\t${source:Package}\t${source:Version}\n' > "$parts/toolchain-packages.tsv"

# The source-kit build uses Clang and lld. Keep GCC's driver, headers, CRT and
# linker libraries, which Clang and the AppImage packager still locate.
# Runtime validation uses the host's graphics drivers. The build uses LLVM 20
# and headless tools, so exclude the Focal desktop assets and Mesa's old LLVM.
tar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner -cf - \
    --exclude='usr/share/man' --exclude='usr/share/info' --exclude='usr/share/locale' \
    --exclude='usr/share/icons' --exclude='usr/share/gir-1.0' \
    --exclude='usr/lib/x86_64-linux-gnu/dri' --exclude='usr/lib/x86_64-linux-gnu/libLLVM-12.so*' \
    --exclude='usr/lib/python3.8/test' \
    --exclude='opt/cmake/share/cmake-3.31/Templates/Windows/Windows_TemporaryKey.pfx' \
    --exclude='usr/libexec/gcc/*/cc1' --exclude='usr/libexec/gcc/*/cc1plus' \
    --exclude='usr/libexec/gcc/*/lto1' --exclude='usr/bin/*lto-dump*' \
    --exclude='usr/lib/llvm-*/bin/llvm-exegesis' \
    --exclude='opt/cmake/bin/cmake-gui' --exclude='opt/cmake/bin/ccmake' \
    --exclude='opt/cmake/bin/cpack' --exclude='opt/cmake/bin/ctest' \
    --exclude='opt/cmake/doc' \
    --exclude='usr/lib/debug' -C / bin lib lib64 usr opt/cmake etc/alternatives etc/ld.so.cache etc/ld.so.conf \
    etc/ld.so.conf.d etc/passwd etc/group etc/nsswitch.conf etc/hosts etc/os-release etc/localtime \
    -C "$parts" opt/pwsh dev proc work kit stage game tmp toolchain-packages.tsv |
  gzip -6n > "$out/focal-toolchain.tar.gz.partial"
mv -f "$out/focal-toolchain.tar.gz.partial" "$out/focal-toolchain.tar.gz"
(cd "$out" && sha256sum focal-toolchain.tar.gz > focal-toolchain.tar.gz.sha256)
(
  cd /
  sha256sum usr/bin/clang-20 usr/bin/ld.lld-20 opt/cmake/bin/cmake usr/bin/ninja \
    usr/lib/x86_64-linux-gnu/libLLVM.so.20.1
  cd "$parts"
  sha256sum opt/pwsh/pwsh
) > "$out/focal-toolchain-files.sha256"

download 'https://archive.ubuntu.com/ubuntu/pool/universe/p/proot/proot_5.1.0-1.3_amd64.deb' \
  "$out/proot.deb" 01a5d27c4ac16e184bdb356c9e69fa7d494325ac653c4cd64fae4c3fc63cdbbb
download 'https://archive.ubuntu.com/ubuntu/pool/main/t/talloc/libtalloc2_2.3.3-0ubuntu0.20.04.1_amd64.deb' \
  "$out/libtalloc2.deb" dcc0bb520cecb006ad6155dacc6bed5b70bef49e5dd7949941236a1fc87c7062
printf '%s\n' "$out/focal-toolchain.tar.gz"
