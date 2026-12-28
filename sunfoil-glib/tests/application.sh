#!/bin/sh
# SPDX-License-Identifier: MIT
set -eu

app=$1
log="$XDG_RUNTIME_DIR/sunfoil-glib.log"

"$app" > "$log" 2>&1 &
pid=$!
cleanup() {
    status=$?
    if [ "$status" -ne 0 ]; then
        kill -KILL "$pid" 2>/dev/null || true
        wait "$pid" 2>/dev/null || true
        cat "$log" >&2
    fi
}
trap cleanup EXIT

wait_for() {
    for attempt in $(seq 1 150); do
        kill -0 "$pid"
        if grep -qx "$1" "$log"; then
            return
        fi
        sleep 0.05
    done
    echo "Application did not report '$1'" >&2
    return 1
}

wait_for ready

# Both invocations must forward to the primary without initializing video.
SDL_VIDEODRIVER=unavailable "$app"
"$2" call --session --dest org.sunroom.GLibTest --object-path /org/sunroom/GLibTest \
    --method org.freedesktop.Application.ActivateAction close '[]' '{}'
wait_for closed
status=0
SDL_VIDEODRIVER=unavailable "$app" --finish || status=$?
test "$status" -eq 17
wait "$pid"
