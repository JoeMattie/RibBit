#!/bin/bash
# The trial server must already be listening on 127.0.0.1:8137.
set -eu
driver=$(cd "$(dirname "$0")" && pwd)/check.mjs
mkdir -p "${1:?Usage: app/browser/tests/run.sh EVIDENCE_DIRECTORY}"
cd "$1"
mkdir -p captures
profile=$(mktemp -d "$PWD/profile.XXXXXXXX")
nice -n 10 '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome' \
    --headless --mute-audio --no-first-run --no-default-browser-check \
    --disable-background-networking --disable-component-update --disable-sync \
    --remote-debugging-address=127.0.0.1 --remote-debugging-port=0 \
    --user-data-dir="$profile" about:blank >chrome.log 2>&1 &
pid=$!
cleanup() {
    kill "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
    rm -r -- "$profile"
}
trap cleanup EXIT
shift
"$@" node "$driver" "$profile"
