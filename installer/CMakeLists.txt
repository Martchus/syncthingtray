cmake_minimum_required(VERSION 3.17.0 FATAL_ERROR)

# Included from tray/CMakeLists.txt for Windows builds. It configures the Inno
# Setup script with the project's metadata and, when the Inno Setup compiler is
# available, adds the "installer" target to the regular build. The configured
# script (syncthingtray.iss) is also what CI passes to the compiler on Windows
# after generating it during the cross build.

# Values that describe the bundle the installer is built for. They follow the
# same naming as the Windows release bundles (see the build job in the CI
# workflow).
if (QT_MAJOR_VERSION STREQUAL "5")
    set(setup_base_name "syncthingtray-qt5")
    set(setup_app_suffix "Qt 5")
else ()
    set(setup_base_name "syncthingtray")
    set(setup_app_suffix "")
endif ()
set(setup_exe_name "${setup_base_name}.exe")
if (BUILD_CLI_WRAPPER)
    set(setup_cli_exe_name "${setup_base_name}-cli.exe")
else ()
    set(setup_cli_exe_name "")
endif ()

string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" setup_processor)
if (CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(setup_arch "i686")
    set(setup_arch_allowed "")
    set(setup_arch_64bit "")
elseif (setup_processor MATCHES "aarch64|arm64")
    set(setup_arch "aarch64")
    set(setup_arch_allowed "arm64")
    set(setup_arch_64bit "arm64")
else ()
    set(setup_arch "x86_64")
    set(setup_arch_allowed "x64compatible")
    set(setup_arch_64bit "x64compatible")
endif ()
set(setup_output_base_filename
    "${setup_base_name}-${META_APP_VERSION}-${setup_arch}-w64-mingw32_setup")

# Offer exactly the languages the application ships: a locale is added only
# if tray/translations contains a matching .ts file. Locales without an Inno
# Setup language file (Chinese) are left out; English is the base language.
set(setup_languages "")
set(setup_language_candidates "cs:Czech" "de:German" "fr:French" "pt_BR:BrazilianPortuguese" "ru:Russian")
file(GLOB setup_translations RELATIVE "${PROJECT_SOURCE_DIR}/tray/translations"
     "${PROJECT_SOURCE_DIR}/tray/translations/*.ts")
foreach (candidate IN LISTS setup_language_candidates)
    string(REPLACE ":" ";" parts "${candidate}")
    list(GET parts 0 locale)
    list(GET parts 1 language_file)
    foreach (translation IN LISTS setup_translations)
        if (translation MATCHES "_${locale}[_.]")
            string(APPEND setup_languages
                   "Name: \"${locale}\"; MessagesFile: \"compiler:Languages\\${language_file}.isl\"\n")
            break ()
        endif ()
    endforeach ()
endforeach ()
string(STRIP "${setup_languages}" SETUP_LANGUAGES)

set(SETUP_EXE_NAME "${setup_exe_name}")
set(SETUP_CLI_EXE_NAME "${setup_cli_exe_name}")
set(SETUP_ARCH_ALLOWED "${setup_arch_allowed}")
set(SETUP_ARCH_64BIT "${setup_arch_64bit}")
set(SETUP_APP_SUFFIX "${setup_app_suffix}")
set(SETUP_OUTPUT_BASE_FILENAME "${setup_output_base_filename}")

set(setup_script_template "${CMAKE_CURRENT_SOURCE_DIR}/syncthingtray.iss.in")
set(setup_script "${CMAKE_CURRENT_BINARY_DIR}/syncthingtray.iss")
set(setup_license_file "${PROJECT_SOURCE_DIR}/LICENSES-windows-distribution.md")
configure_file("${setup_script_template}" "${setup_script}" @ONLY)

# Add the "installer" target when Inno Setup is available (native Windows
# builds). Cross builds still generate the script above for the Windows CI job
# that runs the compiler.
find_program(INNO_SETUP_COMPILER NAMES ISCC.exe ISCC)
if (NOT INNO_SETUP_COMPILER)
    message(STATUS "Inno Setup compiler not found; target 'installer' is not available (script generated: ${setup_script})")
    return ()
endif ()

set(setup_output "${CMAKE_CURRENT_BINARY_DIR}/${setup_output_base_filename}.exe")
set(setup_iscc_args
    "/dSourceDir=$<TARGET_FILE_DIR:${META_TARGET_NAME}>"
    "/dOutputDir=${CMAKE_CURRENT_BINARY_DIR}"
    "/dLicenseFile=${setup_license_file}"
    "/dExeName=$<TARGET_FILE_NAME:${META_TARGET_NAME}>")
if (setup_cli_exe_name)
    list(APPEND setup_iscc_args "/dCliExeName=${setup_cli_exe_name}")
endif ()
set(setup_dependencies "${setup_script}" "${setup_license_file}" "${META_TARGET_NAME}")
if (WINDOWS_ICON_PATH)
    list(APPEND setup_iscc_args "/dIconFile=${WINDOWS_ICON_PATH}")
endif ()

add_custom_command(
    OUTPUT "${setup_output}"
    COMMAND "${INNO_SETUP_COMPILER}" ${setup_iscc_args} "${setup_script}"
    DEPENDS ${setup_dependencies}
    VERBATIM
    COMMENT "Building Windows installer ${setup_output}")

add_custom_target(installer DEPENDS "${setup_output}")
