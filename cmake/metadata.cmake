# Project metadata that has to stay consistent across every consumer: the CMake
# build, the Windows installer script and the CI packaging. This file is the
# only place these values are defined, so it is included both by the top-level
# CMakeLists.txt and by installer/GenerateSetupScript.cmake, which runs in
# script mode (`cmake -P`) without configuring a build tree.

set(META_PROJECT_NAME syncthingtray)
set(META_APP_AUTHOR "Martchus")
set(META_APP_AUTHOR_MAIL "martchus@gmx.net")
set(META_APP_NAME "Syncthing Tray")
set(META_SYNCTHING_NAME "Syncthing")
set(META_VERSION_MAJOR 2)
set(META_VERSION_MINOR 1)
set(META_VERSION_PATCH 11)
set(META_RELEASE_DATE "2026-12-08")
set(META_SOVERSION 43)
