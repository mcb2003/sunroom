#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu

# The Pixman headless compositor accepts shared-memory buffers from Lavapipe.
if [ -n "${SUNROOM_TEST_VULKAN_ICD:-}" ]; then
    export VK_DRIVER_FILES="${VK_DRIVER_FILES:-$SUNROOM_TEST_VULKAN_ICD}"
fi
unset DBUS_SESSION_BUS_ADDRESS AT_SPI_BUS_ADDRESS
log="$XDG_RUNTIME_DIR/daylight.log"
SDL_VIDEODRIVER=wayland WAYLAND_DEBUG=client "$1" > "$log" 2>&1 &
pid=$!
cleanup() {
    status=$?
    kill "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
    if [ "$status" -ne 0 ]; then
        tail -n 100 "$log" >&2
    fi
}
trap cleanup EXIT

# Wait for a frame callback on the XDG surface after a buffer is attached.
frame_seen() {
    awk '
        match($0, /get_xdg_surface\(new id xdg_surface#[0-9]+, wl_surface#[0-9]+\)/) {
            surface = substr($0, RSTART, RLENGTH)
            sub(/^.*wl_surface#/, "wl_surface#", surface)
            sub(/\)$/, "", surface)
        }
        surface && index($0, surface ".attach(wl_buffer#") { attached = 1 }
        attached && index($0, surface ".commit()") { committed = 1 }
        surface && index($0, surface ".frame(new id wl_callback#") {
            match($0, /wl_callback#[0-9]+/)
            callbacks[substr($0, RSTART, RLENGTH)] = 1
        }
        {
            for (callback in callbacks) {
                if (index($0, callback ".done(")) {
                    if (committed) {
                        ready = 1
                        exit
                    }
                    delete callbacks[callback]
                }
            }
        }
        END { exit !ready }
    ' "$log"
}

for attempt in $(seq 1 160); do
    kill -0 "$pid"
    if frame_seen; then
        kill -TERM "$pid"
        wait "$pid"
        exit 0
    fi
    sleep 0.05
done

echo "Daylight did not receive a frame callback" >&2
exit 1
