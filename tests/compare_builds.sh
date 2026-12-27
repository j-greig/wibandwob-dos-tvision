#!/bin/bash
# Compares this checkout with a commit: what the animated windows draw, what the desktop answers, what its
# commands answer to good and bad parameters, and what is on the screen while a person works the editor,
# FIGlet, paint, the gallery and the launcher.
#   tests/compare_builds.sh [commit]        (default origin/main; about 3 minutes the first time, then 2 minutes)
# Builds live in ${WWDOS_COMPARE_DIR:-/tmp/wwdos-compare}. Exit 1 when anything differs; the diffs stay there.
set -e
cd "$(dirname "$0")/.."
ref=$(git rev-parse "${1:-origin/main}")
dir=${WWDOS_COMPARE_DIR:-/tmp/wwdos-compare}
mkdir -p "$dir"

# The commit's tree, with this checkout's submodules and this checkout's two recorders.
before=$dir/src-$ref
if [ ! -d "$before" ]; then
  mkdir "$before.part"
  git archive "$ref" | tar -x -C "$before.part"
  for v in tvision tvterm MicropolisCore; do rmdir "$before.part/vendor/$v" 2>/dev/null || true; ln -s "$PWD/vendor/$v" "$before.part/vendor/$v"; done
  mv "$before.part" "$before"
fi

fast=()        # a second build of the same file comes from the compiler cache
command -v ccache >/dev/null && fast=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
export CCACHE_DIR=${CCACHE_DIR:-/tmp/wwdos-ccache}

build() {   # source tree, build directory
  cmake -S "$1" -B "$2" -DCMAKE_BUILD_TYPE=Release "${fast[@]}" > "$2.log" 2>&1 &&
    cmake --build "$2" --target wwdos -j4 >> "$2.log" 2>&1 || { tail -20 "$2.log"; exit 2; }
  # The recorder links the app's own objects, all but wwdos_app.cpp, whichever tree they came from.
  local objects=$2/objects.a
  rm -f "$objects"
  find "$2/app/CMakeFiles/wwdos.dir" -name '*.o' ! -name 'wwdos_app*' -print0 | xargs -0 ar rcs "$objects"
  local extra="-lncursesw"
  [ "$(uname)" = Darwin ] && extra="-lncurses -framework AudioToolbox -framework CoreFoundation -framework CoreMIDI" || extra="$extra -ltinfo -lcrypto -lutil -rdynamic"
  ${CXX:-c++} -std=gnu++14 -O1 -I"$1/app" -Ivendor/tvision/include -o "$2/view_frames" tests/views/view_frames.cpp "$objects" \
    "$2/libtvterm-core.a" "$2/app/libmicropolis_bridge.a" "$2/app/libmicropolis_native.a" "$2/vendor/tvision/libtvision.a" \
    "$2/vendor/tvterm/deps/vterm/libvterm.a" -lpthread $extra >> "$2.log" 2>&1 || { grep -m9 error "$2.log"; exit 2; }
}
[ -x "$dir/build-$ref/view_frames" ] && [ "$dir/build-$ref/view_frames" -nt tests/views/view_frames.cpp ] || build "$before" "$dir/build-$ref"
build "$PWD" "$dir/build-now"

record() {   # build directory, name
  local n=compare$$$2
  rm -f "$dir/$2.done"
  tmux -L "$n" new-session -d -s v -x 100 -y 34 "'$1/view_frames' '$dir/$2.views' cells 2>'$dir/$2.err'; echo \$? > '$dir/$2.done'"
  for _ in $(seq 1 300); do [ -f "$dir/$2.done" ] && break; sleep 0.1; done
  tmux -L "$n" kill-server 2>/dev/null || true
  [ "$(cat "$dir/$2.done")" = 0 ] || { echo "view_frames failed for $2"; exit 2; }
  python3 tests/desk_record.py "$1/app/wwdos" "$dir/$2.desk" "$n"
  python3 tests/command_record.py "$1/app/wwdos" "$dir/$2.commands" "${n}c"   # a closing desk still unlinks its socket
  python3 tests/desk_screens.py "$1/app/wwdos" "$dir/$2.screens" "${n}s"     # a new name: the last desk may still be removing its socket
}
record "$dir/build-$ref" before & p=$!
record "$dir/build-now" after
wait $p

status=0
for part in views desk commands screens; do
  if diff -a "$dir/before.$part" "$dir/after.$part" > "$dir/$part.diff"; then
    echo "$part: the same"
  else
    echo "$part: $(grep -ac '^[<>]' "$dir/$part.diff") lines differ, see $dir/$part.diff"
    status=1
  fi
done
echo "frames compared: $(grep -ac ' text ' "$dir/after.views")"
exit $status
