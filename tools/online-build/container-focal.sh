#!/usr/bin/env bash
# Ubuntu 20.04 (glibc 2.31) trees for building and for running the Linux package, with unprivileged user namespaces:
# no root, no Docker, nothing installed on the system. See docs/online-build.md.
#   container-focal.sh create NAME
#   container-focal.sh run NAME [--bind SRC DST]... [--ro SRC DST]... -- command...
#   container-focal.sh remove NAME
# SSF2T_FOCAL: folder that holds the trees (default ~/ssf2t-focal). Needs util-linux unshare, newuidmap/newgidmap and a
# subordinate id range for this user (/etc/subuid, /etc/subgid). The network is the host's.
set -euo pipefail

BASE_URL=https://cdimage.ubuntu.com/ubuntu-base/releases/20.04/release
BASE_TAR=ubuntu-base-20.04.5-base-amd64.tar.gz
BASE_SHA256=60e216b60947653dc8989be3821380268315b99b2959c29882781541bfe5a426
FOCAL="${SSF2T_FOCAL:-$HOME/ssf2t-focal}"

fail() { echo "ERROR: $*" >&2; exit 1; }
userns() { unshare --user --map-root-user --map-auto "$@"; }

# Second stage, already inside the new namespaces: mount, then change root. Mounts vanish when the command ends.
if [ "${1:-}" = __enter ]; then
  tree="$2"
  shift 2
  mount --rbind /dev "$tree/dev"
  mount -t tmpfs tmpfs "$tree/dev/shm"   # private: the game's shared memory files never reach the host
  mount -t proc proc "$tree/proc"
  mount --rbind /sys "$tree/sys"
  mount -t tmpfs tmpfs "$tree/tmp"
  while [ "$1" != -- ]; do
    mode="$1" source="$2" target="$tree$3"
    shift 3
    if [ -d "$source" ]; then mkdir -p "$target"; else mkdir -p "$(dirname "$target")"; [ -e "$target" ] || : > "$target"; fi
    mount --bind "$source" "$target"
    if [ "$mode" = --ro ]; then
      mount -o remount,bind,ro "$target" || fail "cannot make $source read-only"
    fi
  done
  shift
  exec env -i HOME=/root TERM="${TERM:-dumb}" LANG=C.UTF-8 \
    PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin chroot "$tree" "$@"
fi

action="${1:-}"
name="${2:-}"
[[ "$name" =~ ^[a-z0-9-]+$ ]] || fail "usage: $0 create|run|remove NAME ..."
tree="$FOCAL/$name"
for tool in unshare newuidmap newgidmap sha256sum curl; do
  command -v "$tool" >/dev/null || fail "$tool not found"
done

case "$action" in
  create)
    [ ! -e "$tree" ] || fail "$tree already exists"
    mkdir -p "$FOCAL"
    tar="$FOCAL/$BASE_TAR"
    if [ ! -f "$tar" ] || ! echo "$BASE_SHA256  $tar" | sha256sum -c --status -; then
      curl -fsSL -o "$tar" "$BASE_URL/$BASE_TAR"
    fi
    echo "$BASE_SHA256  $tar" | sha256sum -c --status - || fail "$tar does not match its pinned SHA-256"
    mkdir "$tree"
    userns tar -xzf "$tar" -C "$tree" --numeric-owner
    userns cp -L /etc/resolv.conf "$tree/etc/resolv.conf"
    echo "Ubuntu 20.04 tree: $tree"
    ;;
  run)
    [ -d "$tree" ] || fail "$tree does not exist (create it first)"
    shift 2
    binds=()
    while [ "${1:-}" = --bind ] || [ "${1:-}" = --ro ]; do
      [ -e "$2" ] || fail "$2 does not exist"
      binds+=("$1" "$(realpath "$2")" "$3")
      shift 3
    done
    [ "${1:-}" = -- ] && [ $# -gt 1 ] || fail "usage: $0 run NAME [--bind SRC DST] [--ro SRC DST] -- command..."
    exec unshare --user --map-root-user --map-auto --mount --pid --fork --kill-child \
      bash "$(realpath "$0")" __enter "$tree" "${binds[@]}" "$@"
    ;;
  remove)
    [ -d "$tree/etc" ] || fail "$tree is not a tree made by this script"
    userns rm -rf --one-file-system "$tree"
    echo "removed $tree"
    ;;
  *) fail "usage: $0 create|run|remove NAME ..." ;;
esac
