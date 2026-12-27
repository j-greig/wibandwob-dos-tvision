#!/usr/bin/env bash
# Makes a fresh Debian or Ubuntu machine ready to run, film and change WibWob-DOS. Safe to run again.
#
#   tools/cloud_setup.sh             submodules, packages, and build/app/wwdos
#   tools/cloud_setup.sh --save      the same, then keep the build for the next machine
#   tools/cloud_setup.sh --compile   compile even when a kept build matches
#   tools/cloud_setup.sh --ready     a kept build or nothing, no compiling. When HEAD has none yet, the checkout goes back
#                                    to the newest commit in its history that has one
#
# A kept build is used when its source is the same as HEAD's and nothing under app/ is changed. It comes from
# WWDOS_READY (default: our project's shared folder), else from the "ready-builds" release on GitHub, which
# .github/workflows/ready-build.yml fills after a change to app/ reaches main. With neither, this compiles, using the
# compiler cache from the same two places when there is one, so a change to app/ compiles in seconds.
set -euo pipefail
cd "$(dirname "$0")/.."
START=$SECONDS
READY=${WWDOS_READY:-/mnt/project-files/wibwob/dos-ready}
RELEASE=${WWDOS_RELEASE:-https://github.com/j-greig/wibandwob-dos-tvision/releases/download/ready-builds}
SAVE=0 COMPILE=0 READY_ONLY=0
for a in "$@"; do case $a in --save) SAVE=1 ;; --compile) COMPILE=1 ;; --ready) READY_ONLY=1 ;; *) sed -n '2,14p' "$0"; exit 2 ;; esac; done
say() { echo "[$((SECONDS - START))s] $*"; }
export CCACHE_DIR=${CCACHE_DIR:-/tmp/wwdos-ccache} CCACHE_BASEDIR=$PWD CCACHE_NOHASHDIR=1 CCACHE_COMPRESS=1
# The compiler is known by its version, so a cache made on another machine with the same one is used here.
export CCACHE_COMPILERCHECK=${CCACHE_COMPILERCHECK:-%compiler% -dumpfullversion}
export CCACHE_SLOPPINESS=${CCACHE_SLOPPINESS:-locale}      # else a machine with another LANG finds nothing in it

get_submodules() {      # the pinned commits only, all at once; a failure names the module
  local m pids=()
  git submodule --quiet init      # first and once: three at a time would fight over .git/config
  for m in vendor/tvision vendor/tvterm vendor/MicropolisCore; do
    [ -n "$(ls -A $m 2>/dev/null)" ] && continue
    (git submodule update --depth 1 $m >/tmp/submodule-$(basename $m).log 2>&1 || { echo "could not fetch $m:"; cat /tmp/submodule-$(basename $m).log; exit 1; }) & pids+=($!)
  done
  for m in "${pids[@]}"; do wait "$m"; done
  [ -n "$(ls -A vendor/tvterm/deps/tvision 2>/dev/null)" ] || git -C vendor/tvterm submodule --quiet update --init --recursive --depth 1
}

packages() {
  python3 -c 'import numpy, numba, PIL, pyfiglet, scipy' 2>/dev/null ||      # tools/requirements-film.txt
    PIP_BREAK_SYSTEM_PACKAGES=1 PIP_ROOT_USER_ACTION=ignore python3 -m pip install -q -r tools/requirements-film.txt
  local want=() p
  local tools=(tmux:tmux); [ $READY_ONLY = 1 ] || tools+=(ccache:ccache ninja:ninja-build cmake:cmake)
  for p in "${tools[@]}"; do command -v "${p%%:*}" >/dev/null || want+=("${p##*:}"); done
  [ -e /usr/share/fonts/truetype/noto/NotoSerifTibetan-Regular.ttf ] || want+=(fonts-noto-core)      # ༼ and ༽
  [ ${#want[@]} = 0 ] && return
  local root=""; [ "$(id -u)" = 0 ] || root=sudo
  timeout 100 $root apt-get install -y -q "${want[@]}" >/tmp/apt.log 2>&1 ||
    { timeout 100 $root apt-get update -q >/tmp/apt.log 2>&1 || true; timeout 200 $root apt-get install -y -q "${want[@]}" >>/tmp/apt.log 2>&1; } ||
    { echo "packages missing: ${want[*]} (see /tmp/apt.log)"; return 1; }
}

works() { [ -x "$1" ] && ! ldd "$1" 2>&1 | grep -q 'not found'; }
source_key() { local c=${1:-HEAD}; { git rev-parse $c:app $c:CMakeLists.txt $c:vendor/tvision $c:vendor/tvterm $c:vendor/MicropolisCore; uname -m; } | sha256sum | cut -c1-16; }

KEY=$(source_key)
CLEAN=1; [ -z "$(git status --porcelain -- app CMakeLists.txt)" ] || CLEAN=0
packages & P=$!
kept_build() {      # KEY -> build/app/wwdos, or fails
  local from=$READY/$1.gz
  if [ ! -e "$from" ]; then
    from=/tmp/wwdos-$1-$$.gz
    [ "$(uname -s)" = Linux ] && curl -fsSL --max-time 60 -o "$from" "$RELEASE/$1.gz" 2>/dev/null || return 1
  fi
  mkdir -p build/app
  rm -f build/app/wwdos
  gunzip -c "$from" > build/app/wwdos && chmod +x build/app/wwdos && works build/app/wwdos || { say "the kept build $1 does not run here"; return 1; }
}
if [ $COMPILE = 0 ] && [ $CLEAN = 1 ]; then
  if kept_build "$KEY"; then wait $P; say "ready: build/app/wwdos, kept build $KEY"; exit 0; fi
  if [ $READY_ONLY = 1 ]; then
    tried=$KEY
    for c in $(git log --format=%H -n 40); do
      k=$(source_key "$c" 2>/dev/null) || continue
      [ "$k" = "$tried" ] && continue
      tried=$k
      if kept_build "$k"; then git checkout -q "$c"; wait $P; say "ready: build/app/wwdos, kept build $k, checkout now at ${c:0:7}"; exit 0; fi
    done
  fi
fi
[ $READY_ONLY = 0 ] || { wait $P; say "no kept build for this machine"; exit 1; }
get_submodules & S=$!
wait $P; wait $S; say "packages and submodules"
CACHE=ccache-$(uname -m)-$(${CXX:-c++} -dumpfullversion).tar
if [ ! -d "$CCACHE_DIR" ]; then
  # GitHub's first: it is made again after each change to app/, and the one in the shared folder only by --save.
  from=/tmp/$CACHE
  [ "$(uname -s)" = Linux ] && curl -fsSL --max-time 60 -o "$from" "$RELEASE/$CACHE" 2>/dev/null || { rm -f "$from"; from=$READY/ccache.tar; }
  if [ -e "$from" ]; then mkdir -p "$CCACHE_DIR"; tar -xf "$from" -C "$CCACHE_DIR"; ccache -z >/dev/null; say "compiler cache from $from"; fi
fi
# The compiler cache cannot keep what is made with a precompiled header.
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON >/tmp/wwdos-cmake.log 2>&1 || { tail -20 /tmp/wwdos-cmake.log; exit 1; }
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
