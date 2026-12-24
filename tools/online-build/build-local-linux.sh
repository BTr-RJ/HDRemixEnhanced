#!/bin/bash
set -euo pipefail

kit="$(cd -- "$(dirname -- "$0")" && pwd)"
fail() { printf '%s\n' "$*" >&2; exit 1; }
progress() { printf 'progress %s %s\n' "$1" "$2"; }

data= game= update= output= expected=
for option in "$@"; do
  case "$option" in
    --install=*) data="${option#*=}" ;;
    --game=*) game="${option#*=}" ;;
    --title-update=*) update="${option#*=}" ;;
    --stage=*) output="${option#*=}" ;;
    --expected-version=*) expected="${option#*=}" ;;
    *) fail "Unknown setup option: $option" ;;
  esac
done
version="$(<"$kit/version")"
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-(beta|rc|dev)([0-9]+|\.[0-9]+(\.[0-9]+)*)?)?$ ]] || fail 'Invalid source kit version.'
[[ ! "$expected" || "$expected" == "$version" ]] || fail 'The source kit does not match the requested version.'
[[ "$data" = /* && "$data" != / ]] || fail 'Choose an absolute installation directory.'
mkdir -p -- "$data"
data="$(realpath -- "$data")"
[[ "$data" != / && "$data$kit" != *:* && "$data$kit" != *$'\n'* ]] || fail 'The installation path contains an unsupported character.'

work="$data/build-cache/linux"
mkdir -p -- "$work" "$data/runtime"
[[ "$(realpath -- "$work")" == "$work" && "$(realpath -- "$data/runtime")" == "$data/runtime" ]] ||
  fail 'The build cache and runtime must be inside the installation directory.'
exec 9>"$work/build.lock"
flock -n 9 || fail 'A build is already running for this installation.'
for abandoned in "$work"/stage.???????? "$work"/tools.????????; do
  if [[ -d "$abandoned" && ! -L "$abandoned" ]]; then rm -rf -- "$abandoned"; fi
done

progress 0.04 'Validating your original game and Title Update'
args=("--install=$data")
[[ ! "$game" ]] || args+=("--game=$game")
[[ ! "$update" ]] || args+=("--title-update=$update")
"$kit/usr/bin/ssf2t-setup" "${args[@]}" | awk '
  /^progress / { value=$2; $1=$2=""; sub(/^ +/, ""); printf "progress %.3f %s\n", 0.04+0.065*value, $0; fflush(); next }
  { print; fflush() }
'

progress 0.12 'Preparing the pinned Linux toolchain'
read -r digest url total < "$kit/toolchain.lock"
[[ "$digest" =~ ^[0-9a-f]{64}$ && "$url" = https://* && "$total" =~ ^[1-9][0-9]*$ ]] ||
  fail 'Invalid toolchain lock.'
archive="$work/focal-$digest.tar.gz"
check() {
  [[ -f "$1" && ! -L "$1" && "$(stat -c %s -- "$1")" == "$total" ]] &&
    printf '%s  %s\n' "$digest" "$1" | sha256sum -c --status
}
tools="$work/focal-$digest"
check_tools() {
  [[ -d "$1" && ! -L "$1" && -x "$1/usr/bin/clang-20" &&
     -x "$1/usr/bin/ld.lld-20" && -x "$1/opt/pwsh/pwsh" &&
     -x "$1/opt/cmake/bin/cmake" && -x "$1/usr/bin/ninja" ]] &&
    { [[ ! -f "$kit/toolchain-files.sha256" ]] ||
        (cd -- "$1" && sha256sum -c --status "$kit/toolchain-files.sha256"); }
}
[[ ! -L "$tools" && ! -L "$archive" && ! -L "$archive.partial" ]] || fail 'Invalid Linux toolchain cache path.'
if [[ ! -f "$tools/.ready" && -f "$kit/toolchain-files.sha256" ]]; then
  for installed in "$work"/focal-*; do
    [[ "${installed##*/}" =~ ^focal-[0-9a-f]{64}$ && -f "$installed/.ready" ]] || continue
    if check_tools "$installed"; then
      tools="$installed"
      break
    fi
  done
fi
if check_tools "$tools" && [[ -f "$tools/.ready" ]]; then
  progress 0.23 'Using the verified Linux toolchain cache'
else
  if ! check "$archive" 2>/dev/null; then
    companion="${HDREMIX_TOOLCHAIN_ARCHIVE:-}"
    if [[ ! "$companion" && "${APPIMAGE:-}" ]]; then
      neighbor="$(dirname -- "$APPIMAGE")/${url##*/}"
      if [[ -f "$neighbor" ]]; then companion="$neighbor"; fi
    fi
    if [[ "$companion" ]]; then
      check "$companion" || fail 'The toolchain SHA-256 does not match.'
      archive="$companion"
    elif check "$archive.partial" 2>/dev/null; then
      mv -f -- "$archive.partial" "$archive"
    elif command -v curl >/dev/null; then
      partial="$archive.partial"
      initial="$(stat -c %s "$partial" 2>/dev/null || echo 0)"
      if ((initial >= total)); then
        rm -f -- "$partial"
        initial=0
      fi
      started=$SECONDS
      (
        code=0
        curl -fsSL --retry 2 --continue-at - --proto '=https' --proto-redir '=https' -o "$partial" "$url" || code=$?
        # If a server does not implement Range, restart only that transfer.
        if [[ "$code" = 33 ]]; then
          curl -fsSL --retry 2 --proto '=https' --proto-redir '=https' -o "$partial" "$url"
        else
          exit "$code"
        fi
      ) &
      downloader=$!
      while kill -0 "$downloader" 2>/dev/null; do
        now="$(stat -c %s "$partial" 2>/dev/null || echo 0)"
        if ((now < initial)); then initial=0; started=$SECONDS; fi
        elapsed=$((SECONDS - started + 1))
        printf 'download %s %s %s\n' "$now" "$total" "$(((now - initial) / elapsed))"
        sleep 0.4
      done
      wait "$downloader" || fail 'Could not download the Linux toolchain. Resume installation to retry.'
      check "$partial" || fail 'The toolchain SHA-256 does not match.'
      mv -f -- "$partial" "$archive"
    elif command -v wget >/dev/null; then
      if [[ -f "$archive.partial" && "$(stat -c %s -- "$archive.partial")" -ge "$total" ]]; then
        rm -f -- "$archive.partial"
      fi
      wget --https-only --continue -O "$archive.partial" "$url" ||
        fail 'Could not download the Linux toolchain. Resume installation to retry.'
      check "$archive.partial" || fail 'The toolchain SHA-256 does not match.'
      mv -f -- "$archive.partial" "$archive"
    else
      fail 'No system HTTPS downloader is available.'
    fi
  fi
  progress 0.23 'Extracting the Linux toolchain'
  temporary="$(mktemp -d "$work/tools.XXXXXXXX")"
  trap 'rm -rf -- "$temporary"' EXIT
  tar -xzf "$archive" --no-same-owner --no-same-permissions -C "$temporary"
  check_tools "$temporary" || fail 'The Linux toolchain is incomplete or damaged.'
  touch "$temporary/.ready"
  if [[ -d "$tools" && ! -L "$tools" ]]; then rm -rf -- "$tools"; fi
  mv -T -- "$temporary" "$tools"
  trap - EXIT
fi

staging="$(mktemp -d "$work/stage.XXXXXXXX")"
trap 'rm -rf -- "$staging"' EXIT
export PROOT_TMP_DIR="$staging"
# Only an independently running, identified standalone launcher can nominate its own file.
# An extracted SDK installation has no external AppImage to update.
pin=
stage_launcher() {
  local old
  local prior= image=${APPIMAGE:-} pid=$PPID next plan dir entry exe
  [[ -n "$output" && -z "${RECOMPLAUNCHER:-}${RECOMPLAUNCHER_DATA:-}" && -f "$image" ]] || return 0
  for _ in 1 2 3; do
    exe="$(readlink "/proc/$pid/exe" || :)"
    if [[ "$exe" == */usr/bin/HDRemixEnhanced ]]; then
      while IFS= read -r -d '' entry; do
        if [[ "$entry" == APPIMAGE=/* ]]; then prior=${entry#APPIMAGE=}; break; fi
      done < "/proc/$pid/environ"
      break
    fi
    pid="$(awk '/^PPid:/ {print $2}' "/proc/$pid/status" 2>/dev/null || :)"
    [[ "$pid" =~ ^[1-9][0-9]*$ ]] || break
  done
  [[ "$prior" == /*.AppImage && "$prior" != *$'\n'* && -f "$prior" && ! -L "$prior" && "$prior" != "$image" ]] || return 0
  old="$(sha256sum -- "$prior" | cut -d' ' -f1)" || return 0
  case "$old" in
    4dd8eef492c9194ad7195e2625b1b4b3225d1dc783efa24a93562fbc6a664415|\
    af49064376f0499d0885f8a15e93940758d9f5f4613943ac48f001ea694097dc) ;;
    *) return 0 ;;
  esac
  next="$(sha256sum -- "$image" | cut -d' ' -f1)"
  plan="$(printf '%s\n%s %s %s' "$(dirname "$prior")" "$old" "$next" "${prior##*/}")"
  pin="$(printf '%s\n' "$plan" | sha256sum | cut -d' ' -f1)"
  dir="$work/bootstrap-$pin"
  [[ ! -L "$dir" ]] || fail 'Invalid launcher update folder.'
  mkdir -p -m700 -- "$dir"
  if [[ ! -e "$dir/0" ]]; then cp -n --reflink=auto -- "$image" "$dir/0"; fi
  if [[ ! -e "$dir/plan" ]]; then (set -C; printf '%s\n' "$plan" >"$dir/plan"); fi
  [[ ! -L "$dir/0" && ! -L "$dir/plan" && "$(sha256sum "$dir/0" | cut -d' ' -f1)" == "$next" &&
      "$(sha256sum "$dir/plan" | cut -d' ' -f1)" == "$pin" ]] || fail 'Incomplete launcher update.'
}
stage_launcher
build=(/usr/bin/env -i BOOTSTRAP_PIN="$pin" HOME=/work LANG=C.UTF-8 PATH=/opt/cmake/bin:/usr/local/bin:/usr/bin:/bin
       HDREMIX_NO_LOG_FILES="${HDREMIX_NO_LOG_FILES:-}" /bin/bash /kit/build-linux-core.sh "$version")
if command -v unshare >/dev/null && command -v curl >/dev/null &&
    unshare --user --map-root-user --map-auto --mount true 2>/dev/null; then
  mkdir -p "$tools/sys"
  SSF2T_FOCAL="$work" /bin/bash "$kit/container-focal.sh" run "${tools##*/}" \
    --ro "$kit" /kit --bind "$work" /work --ro "$data/game" /game --bind "$staging" /stage -- "${build[@]}"
else
  PROOT_NO_SECCOMP=1 LD_LIBRARY_PATH="$kit/usr/lib/proot" "$kit/usr/bin/proot" -r "$tools" -w /work \
    -b "$kit:/kit" -b "$work:/work" -b "$data/game:/game" -b "$staging:/stage" -b /dev -b /proc "${build[@]}"
fi

progress 0.96 'Validating the locally built AppImage'
target="$staging/HDRemixEnhanced.AppImage"
[[ -x "$target" ]] || fail 'The compilation worker did not produce a complete AppImage.'
unset APPIMAGE APPDIR OWD LD_LIBRARY_PATH
HDREMIX_VERIFY_LOCAL_BUILD=1 SDL_VIDEO_DRIVER=offscreen SDL_VIDEODRIVER=offscreen \
  "$target" --appimage-extract-and-run "--game_data_root=$data/game" ||
  fail 'The new executable could not load the validated TU023 installation.'

if [[ "$output" ]]; then
  [[ "$output" = /* && ! -e "$output" ]] || fail 'Invalid update staging path.'
  mv -T -- "$target" "$output"
else
  active="$data/runtime/HDRemixEnhanced.AppImage"
  if [[ -f "$active" ]]; then
    ln -f -- "$active" "$data/runtime/.previous.AppImage.new"
    mv -Tf -- "$data/runtime/.previous.AppImage.new" "$data/runtime/previous.AppImage"
  fi
  mv -Tf -- "$target" "$active"
  printf '%s\n' "$version" > "$data/runtime/.active-version.new"
  mv -Tf -- "$data/runtime/.active-version.new" "$data/runtime/active-version"
  printf '%s\n' "$version" > "$data/runtime/.ready.new"
  mv -Tf -- "$data/runtime/.ready.new" "$data/runtime/$version.ready"
fi
# Remove only the verified download owned by this cache. Never remove a companion file.
if [[ "$archive" == "$work/focal-$digest.tar.gz" && -f "$archive" && ! -L "$archive" && -f "$tools/.ready" ]]; then
  rm -f -- "$archive" || :
fi
progress 1.0 'Build ready'
