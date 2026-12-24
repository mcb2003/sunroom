#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu

if ! command -v wayland-info >/dev/null; then
    echo "Install wayland-utils to run the headless compositor test."
    exit 77
fi

# Keep the server and the probe isolated from the developer's desktop.
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET
XDG_RUNTIME_DIR=$(mktemp -d)
export XDG_RUNTIME_DIR WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=1 WLR_RENDERER=pixman

"$1" &
pid=$!
cleanup() {
    kill "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
    rm -rf -- "$XDG_RUNTIME_DIR"
}
trap cleanup EXIT

for attempt in $(seq 1 100); do
    [ -S "$XDG_RUNTIME_DIR/wayland-0" ] && break
    kill -0 "$pid"
    sleep 0.05
done

WAYLAND_DISPLAY=wayland-0 wayland-info > "$XDG_RUNTIME_DIR/globals"
for interface in wl_compositor wl_seat wl_output xdg_wm_base; do
    grep -F "'$interface'" "$XDG_RUNTIME_DIR/globals"
done
