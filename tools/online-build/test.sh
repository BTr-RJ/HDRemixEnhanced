#!/usr/bin/env bash
# Builds, in the work copy made by game.sh, the production check and the C++ suites (they are not part of the default
# build) and runs the suites that tools/test.sh lists.
# Suites that need the real game images are reported as skipped (exit 77).
set -uo pipefail
. "$(dirname "$0")/common.sh"
toolchain
WORK="$BUILD/work-linux"
BIN="$WORK/out/build/linux-amd64-release"
[ -f "$BIN/build.ninja" ] || fail "run tools/online-build/game.sh linux first"
# Remove earlier test programs first: a suite must never pass because an old binary was left behind.
find "$BIN" -maxdepth 1 -type f \( -name '*_tests' -o -name '*_stress' -o -name ssf2t_linux_production_check \) -delete
built=0
for target in ssf2t_linux_production_check ssf2t_runtime_tests; do
  if cmake --build "$BIN" --target "$target" -- -k 0 > "$BUILD/build-$target.log" 2>&1; then
    echo "built $target"
  else
    echo "FAIL  building $target ($BUILD/build-$target.log)"
    grep -m8 -E 'error|FAILED' "$BUILD/build-$target.log" | cut -c1-220
    built=1
  fi
done
eval "$(grep -E '^A_[A-Z0-9_]+=' "$WORK/tools/test.sh")"
eval "$(sed -n '/^SUITES=(/,/^)/p' "$WORK/tools/test.sh")"
[ "${#SUITES[@]}" -gt 0 ] || fail "no suites found in tools/test.sh"
log="$(mktemp)"
trap 'rm -f "$log"' EXIT
pass=0 failed=0 skip=0
for suite in "${SUITES[@]}"; do
  IFS='|' read -r what command areas <<<"$suite"
  read -r -a argv <<<"$command"
  if [ ! -x "$BIN/${argv[0]}" ]; then echo "NOT BUILT  ${argv[0]}"; failed=$((failed + 1)); continue; fi
  (cd "$WORK" && SDL_VIDEO_DRIVER=offscreen timeout 300 "$BIN/${argv[0]}" "${argv[@]:1}") >"$log" 2>&1
  status=$?
  case $status in
    0) pass=$((pass + 1)) ;;
    77) echo "SKIP  $what"; skip=$((skip + 1)) ;;
    *) echo "FAIL($status)  $what  [${argv[0]}]"; grep -E '^ *(FAIL|EXCEPTION)|rror:' "$log" | head -6 | cut -c1-220; failed=$((failed + 1)) ;;
  esac
done
echo "passed=$pass skipped=$skip failed=$failed total=${#SUITES[@]}"
[ "$failed" = 0 ] && [ "$built" = 0 ]
