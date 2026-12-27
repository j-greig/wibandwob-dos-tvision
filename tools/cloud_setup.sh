#!/usr/bin/env bash
# Makes a fresh Debian or Ubuntu machine ready to run, film and change WibWob-DOS. Safe to run again.
#
#   tools/cloud_setup.sh --desk me   the quick way to a desk: build/app/wwdos and a desk called "me", running (about a
#                                    second). What only films need goes on installing behind it; run without --desk to wait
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
SAVE=0 COMPILE=0 READY_ONLY=0 DESK=""
usage() { sed -n '2,16p' "$0"; exit 2; }
while [ $# -gt 0 ]; do
  case $1 in
    --save) SAVE=1 ;; --compile) COMPILE=1 ;; --ready) READY_ONLY=1 ;;
    --desk) DESK=${2:-}; case $DESK in ''|-*) usage ;; esac; shift ;;
    *) usage ;;
  esac
  shift
done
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

download() {      # NAME FILE: from the release. A lost connection is tried again: compiling for want of it takes 30 times longer
  local n code
  [ "$(uname -s)" = Linux ] || return 1
  for n in 1 2 3; do
    code=$(curl -fsSL --max-time 60 -w '%{http_code}' -o "$2" "$RELEASE/$1" 2>/dev/null) && return
    [ "$code" = 404 ] && break      # GitHub has not made it (yet)
    say "download of $1 failed (http $code), try $n of 3"; sleep 0.3
  done
  rm -f "$2"; return 1
}
one_at_a_time() { if command -v flock >/dev/null; then (flock 9; "$@") 9>/tmp/wwdos-packages.lock; else "$@"; fi; }
apt_get() {      # PACKAGE...
  local root="" log=/tmp/apt-$1.log wait="-o DPkg::Lock::Timeout=120"; [ "$(id -u)" = 0 ] || root=sudo
  timeout 100 $root apt-get $wait install -y -q "$@" >"$log" 2>&1 ||
    { timeout 100 $root apt-get $wait update -q >"$log" 2>&1 || true; timeout 200 $root apt-get $wait install -y -q "$@" >>"$log" 2>&1; } ||
    { echo "packages missing: $* (see $log)"; return 1; }
}
desk_packages() {      # to run a desk, and to compile one
  local want=() p tools=(tmux:tmux)
  [ $READY_ONLY = 1 ] || tools+=(ccache:ccache ninja:ninja-build cmake:cmake)
  for p in "${tools[@]}"; do command -v "${p%%:*}" >/dev/null || want+=("${p##*:}"); done
  [ ${#want[@]} = 0 ] || apt_get "${want[@]}"
}
film_python() {      # tools/requirements-film.txt
  python3 -c 'import numpy, numba, PIL, pyfiglet, scipy' 2>/dev/null && return
  command -v uv >/dev/null && uv pip install -q --python "$(command -v python3)" --break-system-packages -r tools/requirements-film.txt 2>/dev/null && return
  PIP_BREAK_SYSTEM_PACKAGES=1 PIP_ROOT_USER_ACTION=ignore python3 -m pip install -q -r tools/requirements-film.txt
}
film_font() {      # ༼ and ༽: one file from the release, else the whole package
  local dir=/usr/share/fonts/truetype/noto f=NotoSerifTibetan-Regular.ttf
  [ -e $dir/$f ] && return
  if [ -w /usr/share/fonts ] && mkdir -p $dir && download $f $dir/.$f.$$; then mv $dir/.$f.$$ $dir/$f; return; fi
  apt_get fonts-noto-core
}
film_letters() { command -v figlet >/dev/null || apt_get figlet; }
film_packages() { { film_font; film_letters; } & local f=$!; film_python && wait $f; }
packages() {
  desk_packages
  if [ -n "$DESK" ]; then one_at_a_time film_packages </dev/null >/tmp/wwdos-film-packages.log 2>&1 &
  else one_at_a_time film_packages; fi
}

works() { [ -x "$1" ] && ! ldd "$1" 2>&1 | grep -q 'not found'; }
source_key() { local c=${1:-HEAD}; { git rev-parse $c:app $c:CMakeLists.txt $c:vendor/tvision $c:vendor/tvterm $c:vendor/MicropolisCore; uname -m; } | sha256sum | cut -c1-16; }

KEY=$(source_key)
CLEAN=1; [ -z "$(git status --porcelain -- app CMakeLists.txt)" ] || CLEAN=0
packages & P=$!
kept_build() {      # KEY -> build/app/wwdos, or fails
  local from=$READY/$1.gz new=build/app/wwdos.new.$$ kept=build/app/wwdos.kept
  [ -x build/app/wwdos ] && [ "$(cat $kept 2>/dev/null)" = "$1" ] && [ ! build/app/wwdos -nt $kept ] && return      # here already
  mkdir -p build/app
  [ -e "$from" ] || { from=$new.gz; download "$1.gz" $from || return 1; }
  gunzip -c "$from" > $new || { rm -f $new $new.gz; return 1; }
  rm -f $new.gz
  chmod +x $new && works $new || { rm -f $new; say "the kept build $1 does not run here"; return 1; }
  mv -f $new build/app/wwdos && echo "$1" > $kept      # a new file, so a desk that runs keeps its own
}
newest_build() {      # for the minutes after a merge: the newest build GitHub has, for a source it has not built yet
  local pack=/tmp/wwdos-desk-$$.tgz new=build/app/wwdos.new.$$
  # only main's own source: a branch that changed app/ wants its change, so it compiles
  [ "$(source_key origin/main 2>/dev/null)" = "$KEY" ] && download "desk-$(uname -m).tgz" $pack || return 1
  mkdir -p build/app
  tar -xzOf $pack build/app/wwdos > $new && chmod +x $new && works $new && mv -f $new build/app/wwdos || { rm -f $pack $new; return 1; }
  say "GitHub is still building this source. Until then, the newest build it has: $(tar -xzOf $pack BUNDLE.txt | cut -d, -f1)"
  rm -f $pack build/app/wwdos.kept
}
finish() {      # MESSAGE: the packages are there, and the desk when one was asked for
  wait $P; say "$1"
  [ -n "$DESK" ] || return 0
  WWDOS_BIN=$PWD/build/app/wwdos python3 tools/rexdesk.py up "$DESK"
  say "desk \"$DESK\" is running. From $PWD:"
  echo "  python3 tools/rexdesk.py look $DESK                          its screen as text, and as a PNG
  python3 tools/rexdesk.py ipc $DESK open_scramble             any command; docs/agent-api.md, or: ipc $DESK get_capabilities
  python3 tools/rexdesk.py down $DESK"
}
if [ $COMPILE = 0 ] && [ $CLEAN = 1 ]; then
  if kept_build "$KEY"; then finish "ready: build/app/wwdos, kept build $KEY"; exit 0; fi
  if [ -n "$DESK" ] && newest_build; then finish "ready: build/app/wwdos, a little older than the source (run this again in five minutes, or with --compile)"; exit 0; fi
  if [ $READY_ONLY = 1 ]; then
    tried=$KEY
    for c in $(git log --format=%H -n 40); do
      k=$(source_key "$c" 2>/dev/null) || continue
      [ "$k" = "$tried" ] && continue
      tried=$k
      if kept_build "$k"; then git checkout -q "$c"; finish "ready: build/app/wwdos, kept build $k, checkout now at ${c:0:7}"; exit 0; fi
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
  download "$CACHE" "$from" || from=$READY/ccache.tar
  if [ -e "$from" ]; then mkdir -p "$CCACHE_DIR"; tar -xf "$from" -C "$CCACHE_DIR"; ccache -z >/dev/null; say "compiler cache from $from"; fi
fi
# The compiler cache cannot keep what is made with a precompiled header.
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON >/tmp/wwdos-cmake.log 2>&1 || { tail -20 /tmp/wwdos-cmake.log; exit 1; }
ninja -C build wwdos >/tmp/wwdos-ninja.log 2>&1 || { grep -A12 -m3 -E 'error|FAILED' /tmp/wwdos-ninja.log; exit 1; }
works build/app/wwdos
finish "built: build/app/wwdos"
if [ $SAVE = 1 ]; then
  [ $CLEAN = 1 ] || { echo "not kept: app/ has changes that are not committed"; exit 1; }
  mkdir -p "$READY"
  strip -o /tmp/wwdos-stripped build/app/wwdos
  gzip -c /tmp/wwdos-stripped > "$READY/$KEY.gz.part" && mv "$READY/$KEY.gz.part" "$READY/$KEY.gz"
  tar -cf "$READY/ccache.tar.part" -C "$CCACHE_DIR" . && mv "$READY/ccache.tar.part" "$READY/ccache.tar"
  say "kept as $READY/$KEY.gz"
fi
