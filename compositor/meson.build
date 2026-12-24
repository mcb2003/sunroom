# SPDX-License-Identifier: GPL-3.0-only

executable(
    'sunroom-compositor',
    'sunroom.c',
    # Wayland event callbacks have a fixed signature.
    c_args: ['-DWLR_USE_UNSTABLE', '-Wno-unused-parameter'],
    dependencies: [
        dependency('wlroots-0.20'),
        dependency('wayland-server'),
        dependency('wayland-protocols', version: '>=1.47'),
        dependency('pixman-1'),
        dependency('xkbcommon'),
    ],
    install: true,
)
