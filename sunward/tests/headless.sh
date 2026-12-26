#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu

if [ "$#" -eq 1 ] && ! command -v wayland-info >/dev/null; then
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

export WAYLAND_DISPLAY=wayland-0
if [ "$#" -gt 1 ]; then
    shift
    "$@"
    exit
fi

wayland-info > "$XDG_RUNTIME_DIR/globals"
for interface in wl_compositor wl_seat wl_output wl_fixes xdg_wm_base \
    wp_viewporter wp_single_pixel_buffer_manager_v1 wp_alpha_modifier_v1 \
    wp_fractional_scale_manager_v1 wp_presentation zxdg_output_manager_v1 \
    zxdg_exporter_v1 zxdg_importer_v1 zxdg_exporter_v2 zxdg_importer_v2; do
    grep -F "'$interface'" "$XDG_RUNTIME_DIR/globals"
done
