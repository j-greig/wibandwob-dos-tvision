#!/bin/sh
# st STATE [k=v ...]: report OSC 7501 from a shell (msg= and title= are base64-encoded here). Tests and demos source it.
st() {
  local state=$1; shift; local body="state=$state"
  for kv in "$@"; do
    case $kv in
      msg=*) body="$body:msg=$(printf '%s' "${kv#msg=}" | base64 | tr -d '\n')";;
      title=*) body="$body:title=$(printf '%s' "${kv#title=}" | base64 | tr -d '\n')";;
      *) body="$body:$kv";;
    esac
  done
  printf '\033]7501;%s\033\\' "$body"
}
