#!/bin/sh
# Copy both sites into public/, which is what the Worker serves.
# "assemble.sh local" points them at each other on this machine instead.
set -e
rm -rf public && mkdir public
cp -r site public/site && cp -r club public/club && cp -r site/runtime public/club/runtime
rm -f public/*/*.hocon
if [ "$1" = local ]; then
  grep -rlE '(smalltools|walkers)\.wibandwob\.com' public --include='*.js' --include='*.json' --include='*.html' --exclude-dir=runtime | while read -r f; do
    sed -i.bak -e 's#https://smalltools\.wibandwob\.com#http://localhost:8787#g' -e 's#https://walkers\.wibandwob\.com#http://127.0.0.1:8787#g' "$f" && rm "$f.bak"
  done
fi
