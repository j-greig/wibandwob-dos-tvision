#!/usr/bin/env bash
# bash tools/hooks/test.sh: a copy from a private repository is stopped, in an older commit too; our own file is not. No network.
set -euo pipefail
hook=$(cd "$(dirname "$0")" && pwd)/pre-push
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
export GUARD_ONLY_BESIDE=1 GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t
text() { for i in 1 2 3 4 5 6 7 8 9; do echo "$1, line $i of a drawing"; done; }
make() { git init -q -b main "$t/$1"; git -C "$t/$1" remote add origin "https://github.com/j-greig/$1"; }
commit() { git -C "$t/$1" add -A; git -C "$t/$1" commit -qm "$2"; }
try() { echo "refs/heads/x $(git -C "$t/pub" rev-parse HEAD) refs/heads/x 0000000000000000000000000000000000000000" | (cd "$t/pub" && "$hook" >"$t/out" 2>&1); }
make secret; text private >"$t/secret/a drawing.txt"; commit secret one
make pub; text ours >"$t/pub/ours.txt"; commit pub one
try || { echo "FAIL: our own file was stopped"; cat "$t/out"; exit 1; }
cp "$t/secret/a drawing.txt" "$t/pub/copy.txt"; commit pub two
rm "$t/pub/copy.txt"; commit pub three
if try; then echo "FAIL: a private file went out"; exit 1; fi
grep -q "copy.txt   is a drawing.txt in secret" "$t/out" || { echo "FAIL: it does not say which"; cat "$t/out"; exit 1; }
SHARE=yes try || { echo "FAIL: sharing on purpose was stopped"; exit 1; }
own=$t/pub/.git/hooks/pre-push; mkdir -p "$(dirname "$own")"
printf '#!/bin/sh\ngrep -q refs/heads/x && { echo "own hook says no"; exit 1; }\n' >"$own"; chmod +x "$own"
if SHARE=yes try; then echo "FAIL: the clone's own push hook was passed over"; exit 1; fi
grep -q "own hook says no" "$t/out" || { echo "FAIL: the clone's own hook did not get the refs"; cat "$t/out"; exit 1; }
cp "$hook" "$own"; SHARE=yes try || { echo "FAIL: a copy of this hook in the clone stops the push"; exit 1; }
echo "ok"
