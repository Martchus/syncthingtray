# Generates installer/syncthingtray.iss from installer/syncthingtray.iss.in,
# substituting the project metadata defined in cmake/metadata.cmake.
#
# Run it in script mode, from any host, without configuring a build tree:
#
#   cmake -DOUTPUT_DIR=<build dir> -P installer/GenerateSetupScript.cmake
#
# The generated script is written to <OUTPUT_DIR>/syncthingtray.iss. OUTPUT_DIR
# defaults to the current working directory. The Inno Setup compiler is then
# invoked on the generated file, with the build-specific inputs (source and
# output directories, executable names, architecture) passed as /d definitions.

if (NOT DEFINED OUTPUT_DIR)
    set(OUTPUT_DIR "${CMAKE_BINARY_DIR}")
endif ()

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/metadata.cmake")

# BasicConfig derives META_APP_VERSION from the components in a real build; in
# script mode there is no build system doing that, so derive it the same way.
set(META_APP_VERSION "${META_VERSION_MAJOR}.${META_VERSION_MINOR}.${META_VERSION_PATCH}")

# Derived the same way as in the top-level CMakeLists.txt, so the installer and
# the build agree without either one repeating the other.
set(META_APP_URL "https://${META_APP_AUTHOR}.github.io/${META_PROJECT_NAME}")

# The generated script lives in the build directory, so the icon next to this
# template is referenced by absolute path.
set(SETUP_ICON_FILE "${CMAKE_CURRENT_LIST_DIR}/syncthingtray.ico")

configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/syncthingtray.iss.in"
    "${OUTPUT_DIR}/syncthingtray.iss"
    @ONLY)
