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

# Derive the installer's language list from the translations the application
# actually ships, so the two cannot drift apart. Locales without a matching
# Inno Setup language file (e.g. Chinese) are left out; English is the base
# language and is always present.
set(SETUP_LANGUAGE_FILES
    "cs:Czech"
    "de:German"
    "fr:French"
    "pt_BR:BrazilianPortuguese"
    "ru:Russian")
file(
    GLOB TRANSLATION_FILES
    RELATIVE "${CMAKE_CURRENT_LIST_DIR}/../tray/translations"
    "${CMAKE_CURRENT_LIST_DIR}/../tray/translations/*.ts")
string(REPLACE ";" " " TRANSLATION_FILES_JOINED "${TRANSLATION_FILES}")
set(SETUP_LANGUAGES "")
foreach (LANGUAGE_ENTRY ${SETUP_LANGUAGE_FILES})
    string(REPLACE ":" ";" LANGUAGE_PARTS "${LANGUAGE_ENTRY}")
    list(GET LANGUAGE_PARTS 0 LANGUAGE_LOCALE)
    list(GET LANGUAGE_PARTS 1 LANGUAGE_FILE)
    string(FIND "${TRANSLATION_FILES_JOINED}" "_${LANGUAGE_LOCALE}" TRANSLATION_FOUND)
    if (NOT TRANSLATION_FOUND EQUAL -1)
        string(APPEND SETUP_LANGUAGES
                 "Name: \"${LANGUAGE_LOCALE}\"; MessagesFile: \"compiler:Languages\\${LANGUAGE_FILE}.isl\"\n")
    endif ()
endforeach ()
string(STRIP "${SETUP_LANGUAGES}" SETUP_LANGUAGES)

configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/syncthingtray.iss.in"
    "${OUTPUT_DIR}/syncthingtray.iss"
    @ONLY)
