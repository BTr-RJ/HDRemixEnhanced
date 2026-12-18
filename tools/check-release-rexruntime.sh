#!/usr/bin/env bash
# Verify the Release subset against the same build fingerprint and hashes as the full SDK.
set -euo pipefail
root="$(cd -- "$(dirname -- "$0")/.." && pwd)"
sdk="${1:?Release SDK prefix}"
shift
staged=
while (( $# )); do
  case "$1" in
    --config) [[ "${2:-}" == Release ]] || { echo 'This SDK contains only Release.' >&2; exit 1; }; shift ;;
    --staged) staged="${2:?Missing staged directory}"; shift ;;
    *) echo "Unknown argument: $1" >&2; exit 2 ;;
  esac
  shift
done
. "$root/patches/rexglue-sdk/baseline.env"
stamp="$sdk/rexruntime-patch.txt"
fingerprint="$(bash "$root/tools/build-patched-rexruntime.sh" --list | sed -n 's/^fingerprint //p')"
[[ "$fingerprint" =~ ^[0-9a-f]{64}$ ]]
grep -Fxq "sdk_commit=$SDK_COMMIT" "$stamp"
grep -Fxq "inputs_sha256=$fingerprint" "$stamp"
for lib in librexruntime.so librexgpu-xenos.so; do
  digest="$(sha256sum "$sdk/lib/$lib")"
  digest="${digest%% *}"
  grep -Fxq "$digest  lib/$lib" "$stamp"
  [[ "$digest" != "$OFFICIAL_LINUX_RUNTIME_SHA256" && "$digest" != "$OFFICIAL_LINUX_GPU_SHA256" ]]
  [[ ! "$staged" ]] || cmp -s "$sdk/lib/$lib" "$staged/$lib"
done
