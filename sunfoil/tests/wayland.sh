#!/bin/sh
# SPDX-License-Identifier: MIT
set -eu

# Headless Sunward uses Pixman, which accepts Lavapipe's shared memory buffers.
if [ -n "${SUNROOM_TEST_VULKAN_ICD:-}" ]; then
    export VK_DRIVER_FILES="${VK_DRIVER_FILES:-$SUNROOM_TEST_VULKAN_ICD}"
fi
unset DBUS_SESSION_BUS_ADDRESS AT_SPI_BUS_ADDRESS
export SDL_VIDEODRIVER=wayland
exec "$@"
