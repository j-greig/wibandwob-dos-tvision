#!/usr/bin/env bash
# Makes a fresh cloud machine ready to run, film and change WibWob-DOS. Safe to run again.
#
#   tools/cloud_setup.sh             submodules, packages, and build/app/wwdos
#   tools/cloud_setup.sh --save      the same, then keep the build for the next machine
#   tools/cloud_setup.sh --compile   compile even when a kept build matches
#
# A kept build is used when its source is the same as HEAD's and nothing under app/ is changed. Otherwise the kept
# compiler cache makes the build short. Both are in WWDOS_READY (default: the project's shared folder).
set -euo pipefail
cd "$(dirname "$0")/.."
START=$SECONDS
READY=${WWDOS_READY:-/mnt/project-files/wibwob/dos-ready}
SAVE=0 COMPILE=0
for a in "$@"; do case $a in --save) SAVE=1 ;; --compile) COMPILE=1 ;; *) sed -n '2,10p' "$0"; exit 2 ;; esac; done
say() { echo "[$((SECONDS - START))s] $*"; }
export CCACHE_DIR=${CCACHE_DIR:-/tmp/wwdos-ccache} CCACHE_BASEDIR=$PWD CCACHE_NOHASHDIR=1 CCACHE_COMPRESS=1

get_submodules() {      # the pinned commits only, all at once; a failure names the module
  local m pids=()
  for m in vendor/tvision vendor/tvterm vendor/MicropolisCore; do
    [ -n "$(ls -A $m 2>/dev/null)" ] && continue
    (git submodule update --init --depth 1 $m >/tmp/submodule-$(basename $m).log 2>&1 || { echo "could not fetch $m:"; cat /tmp/submodule-$(basename $m).log; exit 1; }) & pids+=($!)
  done
  for m in "${pids[@]}"; do wait "$m"; done
  [ -n "$(ls -A vendor/tvterm/deps/tvision 2>/dev/null)" ] || git -C vendor/tvterm submodule --quiet update --init --recursive --depth 1
}

packages() {
  python3 -c 'import numpy, numba, PIL, pyfiglet' 2>/dev/null ||
    python3 -m pip install -q --break-system-packages --root-user-action=ignore numpy numba pillow pyfiglet
  local want=() p
  for p in tmux:tmux ccache:ccache ninja:ninja-build cmake:cmake; do command -v "${p%%:*}" >/dev/null || want+=("${p##*:}"); done
  [ -e /usr/share/fonts/truetype/noto/NotoSerifTibetan-Regular.ttf ] || want+=(fonts-noto-core)      # ༼ and ༽
  [ ${#want[@]} = 0 ] && return
  local root=""; [ "$(id -u)" = 0 ] || root=sudo
  timeout 100 $root apt-get install -y -q "${want[@]}" >/tmp/apt.log 2>&1 ||
    { timeout 100 $root apt-get update -q >/tmp/apt.log 2>&1 || true; timeout 200 $root apt-get install -y -q "${want[@]}" >>/tmp/apt.log 2>&1; } ||
    { echo "packages missing: ${want[*]} (see /tmp/apt.log)"; return 1; }
}

works() { [ -x "$1" ] && ! ldd "$1" | grep -q 'not found'; }
source_key() { { git rev-parse HEAD:app HEAD:CMakeLists.txt HEAD:vendor/tvision HEAD:vendor/tvterm HEAD:vendor/MicropolisCore; uname -m; } | sha256sum | cut -c1-16; }

KEY=$(source_key)
CLEAN=1; [ -z "$(git status --porcelain -- app CMakeLists.txt)" ] || CLEAN=0
packages & P=$!
if [ $COMPILE = 0 ] && [ $CLEAN = 1 ] && [ -e "$READY/$KEY.gz" ]; then
  mkdir -p build/app
  rm -f build/app/wwdos
  gunzip -c "$READY/$KEY.gz" > build/app/wwdos && chmod +x build/app/wwdos
  if works build/app/wwdos; then wait $P; say "ready: build/app/wwdos, kept build $KEY"; exit 0; fi
  say "the kept build does not run here; compiling"
fi
get_submodules & S=$!
wait $P; wait $S; say "packages and submodules"
if [ ! -d "$CCACHE_DIR" ] && [ -e "$READY/ccache.tar" ]; then mkdir -p "$CCACHE_DIR"; tar -xf "$READY/ccache.tar" -C "$CCACHE_DIR"; say "compiler cache"; fi
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache >/tmp/wwdos-cmake.log 2>&1 || { tail -20 /tmp/wwdos-cmake.log; exit 1; }
ninja -C build wwdos >/tmp/wwdos-ninja.log 2>&1 || { grep -A12 -m3 -E 'error|FAILED' /tmp/wwdos-ninja.log; exit 1; }
works build/app/wwdos
say "built: build/app/wwdos"
if [ $SAVE = 1 ]; then
  [ $CLEAN = 1 ] || { echo "not kept: app/ has changes that are not committed"; exit 1; }
  mkdir -p "$READY"
  strip -o /tmp/wwdos-stripped build/app/wwdos
  gzip -c /tmp/wwdos-stripped > "$READY/$KEY.gz.part" && mv "$READY/$KEY.gz.part" "$READY/$KEY.gz"
  tar -cf "$READY/ccache.tar.part" -C "$CCACHE_DIR" . && mv "$READY/ccache.tar.part" "$READY/ccache.tar"
  say "kept as $READY/$KEY.gz"
fi
