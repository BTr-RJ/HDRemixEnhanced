#!/usr/bin/env bash
# Assembles a portable online test package from what game.sh and bridge.sh built, and checks it.
#   tools/online-build/package.sh linux       run inside the glibc 2.31 tree: it ships that machine's C++ runtime
#   tools/online-build/package.sh windows
# Needs SSF2T_EOS_SDK_ZIP (third-party notices).
# SSF2T_EOS_CONFIG   optional: the EOS config JSON; the package is refused if any file holds one of its values.
# SSF2T_FORBIDDEN    optional: more strings that must not appear in any file (":" separated), e.g. a user name.
# Never packaged: game files, assets/characters, the EOS config, the Dev Auth tool, logs, debug symbols.
# Output: $SSF2T_BUILD/packages/<name>/, <name>.tar.gz or .zip, .sha256; Linux debug symbols go to <name>-symbols/.
set -euo pipefail
. "$(dirname "$0")/common.sh"
OS="$(platform "${1:-}")"
toolchain
need unzip sha256sum readelf
ZIP="${SSF2T_EOS_SDK_ZIP:-}"
[ -f "$ZIP" ] || fail "set SSF2T_EOS_SDK_ZIP to the EOS C SDK zip"
[ "$(sha "$ZIP")" = "$EOS_SDK_ZIP_SHA256" ] || fail "$ZIP is not the pinned EOS SDK (tools/online-build/versions.env)"

GAME="$OUT/game-$OS"
BRIDGE="$OUT/bridge-$OS"
WORK="$BUILD/work-$OS"
if [ "$OS" = linux ]; then
  PRESET=linux-amd64-release EXE=jogo/ssf2t_hd_remix BRIDGE_EXE=ponte/ssf2t_eos_bridge
  EOS_LIB=libEOSSDK-Linux-Shipping.so GAME_DIR=jogo/
else
  PRESET=win-amd64-release EXE=ssf2t_hd_remix.exe BRIDGE_EXE=eos/eos-p2p-bridge.exe
  EOS_LIB=EOSSDK-Win64-Shipping.dll GAME_DIR=
fi
BIN="$WORK/out/build/$PRESET"
[ -f "$GAME/$(basename "$EXE")" ] || fail "run tools/online-build/game.sh $OS first"
[ -f "$BRIDGE/$(basename "$BRIDGE_EXE")" ] || fail "run tools/online-build/bridge.sh $OS first"
[ -f "$BIN/CMakeCache.txt" ] || fail "missing $BIN/CMakeCache.txt"

if commit="$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null)"; then
  [ -z "$(git -C "$ROOT" status --porcelain --untracked-files=no 2>/dev/null)" ] || commit="$commit-alterado"
else
  commit=local
fi
NAME="SSF2T-online-$commit-$OS-x86_64"
PKGS="$BUILD/packages"
DIR="$PKGS/$NAME"
rm -rf "$DIR"
mkdir -p "$DIR/tools" "$DIR/licencas" "$DIR/${GAME_DIR}assets/launcher"

# Text from a Windows checkout may be CRLF; each file gets the ending its system expects.
copy_lf() { tr -d '\r' < "$1" > "$2"; }
copy_crlf() { sed 's/\r$//; s/$/\r/' "$1" > "$2"; }

copy_lf "$ROOT/tools/online.py" "$DIR/tools/online.py"
copy_lf "$ROOT/tools/eos-casual-direct.py" "$DIR/tools/eos-casual-direct.py"
cp "$ROOT/LICENSE" "$DIR/licencas/SSF2T-LICENSE.txt"
cp "$ROOT/packaging/licenses/ReXGlue-LICENSE.txt" "$ROOT/packaging/licenses/THIRD-PARTY-LICENSES.txt" "$DIR/licencas/"
cp "$DEPS/ggpo-next/LICENSE" "$DIR/licencas/GGPO-Next-LICENSE.txt"
unzip -p "$ZIP" ThirdPartyNotices/ThirdPartySoftwareNotice.txt > "$DIR/licencas/EOS-SDK-ThirdPartySoftwareNotice.txt"
cp "$GAME/assets/launcher/header-art.png" "$DIR/${GAME_DIR}assets/launcher/"

if [ "$OS" = linux ]; then
  SYMBOLS="$PKGS/$NAME-symbols"
  rm -rf "$SYMBOLS"
  mkdir -p "$SYMBOLS" "$DIR/ponte" "$DIR/libcxx"
  cp "$GAME/librexruntime.so" "$GAME/librexgpu-xenos.so" "$GAME/ssf2t_hd_remix.toml" "$DIR/jogo/"
  cp "$GAME/librexruntime.so" "$GAME/librexgpu-xenos.so" "$SYMBOLS/"
  strip --strip-unneeded "$DIR/jogo/librexruntime.so" "$DIR/jogo/librexgpu-xenos.so"
  # The debug sections carry the build folders: they stay outside the package.
  objcopy --only-keep-debug "$GAME/ssf2t_hd_remix" "$SYMBOLS/ssf2t_hd_remix.debug"
  objcopy --strip-debug --add-gnu-debuglink="$SYMBOLS/ssf2t_hd_remix.debug" "$GAME/ssf2t_hd_remix" "$DIR/$EXE"
  strip --strip-unneeded -o "$DIR/$BRIDGE_EXE" "$BRIDGE/ssf2t_eos_bridge"
  cp "$BRIDGE/$EOS_LIB" "$DIR/ponte/"
  for lib in libstdc++.so.6 libgcc_s.so.1; do
    src="$(g++ -print-file-name=$lib 2>/dev/null || true)"
    [ -f "$src" ] || src="/usr/lib/x86_64-linux-gnu/$lib"
    cp -L "$src" "$DIR/libcxx/$lib"
  done
  grep -q GLIBCXX_3.4.32 "$DIR/libcxx/libstdc++.so.6" || fail "this machine's libstdc++ is older than GCC 13"
  [ -f /usr/share/doc/libstdc++6/copyright ] || fail "missing /usr/share/doc/libstdc++6/copyright"
  cp /usr/share/doc/libstdc++6/copyright "$DIR/licencas/libstdc++-copyright.txt"
  cp "$ROOT/packaging/licenses/THIRD-PARTY-LICENSES-LINUX.txt" "$DIR/licencas/"
  for file in ambiente.sh instalar-jogo.sh verificar.sh jogar-online.sh LEIA-ME.txt; do
    copy_lf "$ROOT/tools/portable-linux/$file" "$DIR/$file"
  done
  chmod 755 "$DIR"/{instalar-jogo,verificar,jogar-online}.sh "$DIR/$EXE" "$DIR/$BRIDGE_EXE"
else
  mkdir -p "$DIR/eos" "$DIR/python"
  cp "$GAME"/*.exe "$GAME"/*.dll "$GAME/ssf2t_hd_remix.toml" "$DIR/"
  cp "$BRIDGE"/*.exe "$BRIDGE"/*.dll "$DIR/eos/"
  cp "$BRIDGE"/desktop/{EOSBootstrapper.exe,EOSBootstrapper.ini,EpicOnlineServicesInstaller.exe} "$DIR/"
  copy_lf "$ROOT/tools/online-build/prepare-eos-runtime.ps1" "$DIR/tools/prepare-eos-runtime.ps1"
  PYZIP="$DEPS/python-$PYTHON_EMBED_VERSION-embed-amd64.zip"
  . <(tr -d '\r' < "$ROOT/tools/linux-work.sh")
  download "https://www.python.org/ftp/python/$PYTHON_EMBED_VERSION/$(basename "$PYZIP")" "$PYZIP" "$PYTHON_EMBED_SHA256"
  unzip -q "$PYZIP" -d "$DIR/python"
  cp "$DIR/python/LICENSE.txt" "$DIR/licencas/Python-LICENSE.txt"
  for file in 1-instalar-jogo.cmd 2-verificar.cmd JOGAR-ONLINE.cmd JOGAR-ONLINE-0-QUADROS.cmd JOGAR-ONLINE-RELAY.cmd \
    TESTE-TEMPO-PONTE.cmd LEIA-ME.txt; do
    copy_crlf "$ROOT/tools/portable-win/$file" "$DIR/$file"
  done
fi

# build-facts.json names exactly the packaged files; the launchers refuse anything else. Written by the packaged script,
# whose own hash is part of the record.
python3 -I "$DIR/tools/eos-casual-direct.py" facts --exe "$DIR/$EXE" --bridge "$DIR/$BRIDGE_EXE" --eos-library "$EOS_LIB" \
  --build-dir "$BIN" --ggpo-source "$DEPS/ggpo-next" --root "$WORK" --out "$DIR/build-facts.json" > /dev/null
revision="$(python3 -I -c 'import json,sys; print(json.load(open(sys.argv[1]))["game_revision"])' "$DIR/build-facts.json")"
{
  echo "pacote: $NAME"
  echo "commit: $commit"
  echo "revisao do jogo (precisa ser igual nos dois PCs): $revision"
  echo "GGPO-Next $GGPO_TAG, janela de rollback $GGPO_PREDICTION_FRAMES quadros, TU023"
} > "$DIR/VERSAO.txt"

echo "== Requirements"
if [ "$OS" = linux ]; then
  # Highest version of one symbol family that a file asks of the system ("-" when none).
  wanted() {  # file prefix
    local found
    found="$(readelf -V -W "$1" | awk '/^Version needs section/{on=1; next} /^Version (symbols|definition) section/{on=0} on' |
      grep -oE "Name: $2_[0-9][0-9.]*" | sed "s/.*$2_//" | sort -Vu | tail -1)"
    echo "${found:--}"
  }
  above() { [ "$1" != - ] && [ "$(printf '%s\n' "$1" "$2" | sort -V | tail -1)" != "$2" ]; }  # value limit
  report="$DIR/REQUISITOS.txt"
  printf '%-44s %-8s %-9s %s\n' arquivo GLIBC GLIBCXX CXXABI > "$report"
  bad=0
  while IFS= read -r -d '' file; do
    [ "$(head -c 4 "$file" | tail -c 3)" = ELF ] || continue
    rel="${file#"$DIR"/}"
    c="$(wanted "$file" GLIBC)" x="$(wanted "$file" GLIBCXX)" a="$(wanted "$file" CXXABI)"
    printf '%-44s %-8s %-9s %s\n' "$rel" "$c" "$x" "$a" >> "$report"
    ! above "$c" 2.31 || { echo "  $rel needs GLIBC_$c, above 2.31" >&2; bad=1; }
    # ambiente.sh falls back to libcxx/ by testing for GLIBCXX_3.4.32 only.
    ! above "$x" 3.4.32 || { echo "  $rel needs GLIBCXX_$x, above 3.4.32" >&2; bad=1; }
  done < <(find "$DIR" -type f -print0 | sort -z)
  cat "$report"
  [ "$bad" = 0 ] || fail "the package does not meet the glibc 2.31 baseline"
else
  python3 -I - "$DIR" "$LLVM_BIN/llvm-readobj" <<'PY'
import pathlib, re, subprocess, sys
out = pathlib.Path(sys.argv[1])
system = {n + '.dll' for n in (
    'kernel32 user32 gdi32 advapi32 shell32 ole32 oleaut32 ws2_32 winmm winhttp dxgi bcrypt imm32 setupapi version hid '
    'iphlpapi crypt32 wintrust secur32 dsound shcore d3d12 dwmapi comdlg32 rpcrt4 psapi shlwapi userenv dbghelp cabinet '
    'msi mswsock comctl32 uxtheme ncrypt powrprof cfgmgr32 d3d11 dcomp ntdll opengl32 propsys avrt mmdevapi').split()}
used, bad, total = set(), [], 0
for pe in sorted(p for p in out.rglob('*') if p.suffix.lower() in ('.exe', '.dll', '.pyd')):
    total += 1
    text = subprocess.run([sys.argv[2], '--coff-imports', str(pe)], capture_output=True, text=True, check=True).stdout
    here = {p.name.lower() for p in pe.parent.iterdir()}
    for name in re.findall(r'^\s*Name:\s*(\S+)', text, re.M):
        n = name.lower()
        if n in here:
            continue
        if n in system or n.startswith(('api-ms-win-', 'ext-ms-')):
            used.add(n)
        else:
            bad.append(f'{pe.relative_to(out).as_posix()} -> {name}')
(out / 'REQUISITOS.txt').write_text(
    'Windows 10/11 x64. DLLs do proprio Windows importadas pelos programas do pacote:\n' + '\n'.join(sorted(used)) + '\n',
    encoding='utf-8')
print(f'  {total} programs and DLLs; imports outside Windows and their own folder: {bad or "none"}')
sys.exit(1 if bad else 0)
PY
fi

echo "== Contents check"
python3 -I - "$DIR" <<'PY'
import json, os, pathlib, sys
out = pathlib.Path(sys.argv[1])
names = {'default.xex', 'default.xexp', 'game', 'characters', '__pycache__', 'user_data', 'logs', 'online', 'pacotes',
         'devauth', 'settings.toml', 'eos-config-path.txt'}
suffixes = {'.xex', '.xexp', '.iso', '.fpg', '.log', '.pdb', '.debug', '.dmp', '.pyc', '.sav'}
magic = (b'LIVE', b'PIRS', b'CON ', b'XEX2')
needles = [p for p in os.environ.get('SSF2T_FORBIDDEN', '').split(':') if p]
home = os.environ.get('HOME', '')
if home not in ('', '/', '/root'):
    needles.append(home)
secrets_ = {}
config = os.environ.get('SSF2T_EOS_CONFIG')
if config:
    data = json.loads(pathlib.Path(config).read_text(encoding='utf-8-sig'))
    for key in ('ProductId', 'SandboxId', 'DeploymentId', 'ClientId', 'ClientSecret', 'DevAuthCredential'):
        value = data.get(key)
        if isinstance(value, str) and len(value) >= 6:
            secrets_[key] = value
problems = []
for path in sorted(out.rglob('*')):
    rel = path.relative_to(out).as_posix()
    low = path.name.lower()
    if low in names or path.suffix.lower() in suffixes or (low.startswith('eos') and low.endswith('.json')):
        problems.append(f'forbidden name: {rel}')
    if path.is_symlink():
        problems.append(f'symbolic link: {rel}')
    if not path.is_file():
        continue
    data = path.read_bytes()
    if data[:4] in magic:
        problems.append(f'Xbox 360 package or executable: {rel}')
    folded = data.lower()
    for text in needles:  # reported by position in the list, not by value
        if text.lower().encode() in folded or text.lower().encode('utf-16-le') in folded:
            problems.append(f'forbidden string #{needles.index(text) + 1}: {rel}')
    for key, value in secrets_.items():
        if value.encode() in data or value.encode('utf-16-le') in data:
            problems.append(f'EOS config value {key}: {rel}')
for problem in problems:
    print('  ' + problem)
print(f'  {len(needles)} personal strings and {len(secrets_)} EOS config values searched; problems: {len(problems)}')
sys.exit(1 if problems else 0)
PY

echo "== Archive"
cd "$PKGS"
if [ "$OS" = linux ]; then
  ARCHIVE="$NAME.tar.gz"
  rm -f "$ARCHIVE"
  tar --owner=0 --group=0 --numeric-owner --sort=name -czf "$ARCHIVE" "$NAME"
else
  ARCHIVE="$NAME.zip"
  rm -f "$ARCHIVE"
  python3 -I -c '
import pathlib, sys, zipfile
with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED, compresslevel=9) as out:
    for path in sorted(pathlib.Path(sys.argv[2]).rglob("*")):
        if path.is_file():
            out.write(path, path.as_posix())
' "$ARCHIVE" "$NAME"
fi
sha256sum "$ARCHIVE" > "$ARCHIVE.sha256"
echo "Package ($OS): $PKGS/$ARCHIVE"
echo "  archive $(stat -c %s "$ARCHIVE") bytes, unpacked $(du -sb "$NAME" | cut -f1) bytes"
echo "  game revision $revision"
cat "$ARCHIVE.sha256"
