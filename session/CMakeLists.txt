# SPDX-License-Identifier: GPL-3.0-only

configure_file(sunroom.desktop "${SUNROOM_BUILD_DATADIR}/wayland-sessions/sunroom.desktop" COPYONLY)
install(FILES sunroom.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/wayland-sessions")
