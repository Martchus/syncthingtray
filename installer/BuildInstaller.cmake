# Builds a Windows installer from a Windows build artifact using Inno Setup.
#
#   cmake -DARTIFACTS_DIR=<artifact dir> -DBUILD_DIR=<build dir> \\
#         -P installer/BuildInstaller.cmake
#
# ARTIFACTS_DIR is the artifact uploaded by the Windows build job: the release
# ZIP (*.exe.zip) and the .ico the build generated for the executable. The
# target-specific values (base name, architecture, executable names) are derived
# from the ZIP name <base name>-<version>-<arch>-w64-mingw32.exe.zip, where the
# base name is "syncthingtray" (Qt 6) or "syncthingtray-qt5" (Qt 5). The
# installer script is generated from syncthingtray.iss.in using the project
# metadata from cmake/metadata.cmake. Everything is written to BUILD_DIR. Only
# the Inno Setup compiler itself is Windows-only.

cmake_minimum_required(VERSION 3.21)

if (NOT DEFINED ARTIFACTS_DIR OR "${ARTIFACTS_DIR}" STREQUAL ""
    OR NOT DEFINED BUILD_DIR OR "${BUILD_DIR}" STREQUAL "")
    message(FATAL_ERROR "BuildInstaller.cmake: ARTIFACTS_DIR and BUILD_DIR must be set")
endif ()

# Inno Setup resolves relative paths against the script's own location, so all
# paths handed to it are made absolute here. In script mode there is no binary
# directory, so relative paths are resolved against the invocation directory.
get_filename_component(ARTIFACTS_DIR "${ARTIFACTS_DIR}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
get_filename_component(BUILD_DIR "${BUILD_DIR}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
get_filename_component(project_dir "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

set(payload_dir "${BUILD_DIR}/payload")
set(output_dir "${BUILD_DIR}/installer")
file(REMOVE_RECURSE "${payload_dir}")
file(MAKE_DIRECTORY "${payload_dir}" "${output_dir}")

# Locate the release ZIP and derive the target-specific values from its name.
file(GLOB bundles "${ARTIFACTS_DIR}/*.exe.zip")
list(LENGTH bundles bundle_count)
if (NOT bundle_count EQUAL 1)
    message(FATAL_ERROR "BuildInstaller.cmake: expected one release ZIP in ${ARTIFACTS_DIR}, found ${bundle_count}")
endif ()
get_filename_component(bundle "${bundles}" ABSOLUTE)
get_filename_component(bundle_name "${bundle}" NAME)
if (NOT bundle_name MATCHES "^(.+)-([0-9]+\\.[0-9]+\\.[0-9]+)-(i686|x86_64|aarch64)-w64-mingw32\\.exe\\.zip$")
    message(FATAL_ERROR "BuildInstaller.cmake: cannot derive the target from the release ZIP name ${bundle_name}")
endif ()
set(base_name "${CMAKE_MATCH_1}")
set(bundle_version "${CMAKE_MATCH_2}")
set(arch "${CMAKE_MATCH_3}")
set(archive_arch "${arch}-w64-mingw32")
set(exe_name "${base_name}.exe")
set(cli_exe_name "${base_name}-cli.exe")
if (base_name MATCHES "-qt5$")
    set(app_suffix "Qt 5")
else ()
    set(app_suffix "")
endif ()
set(arch_allowed "")
set(arch_64bit "")
if (arch STREQUAL "x86_64")
    set(arch_allowed "x64compatible")
    set(arch_64bit "x64compatible")
elseif (arch STREQUAL "aarch64")
    set(arch_allowed "arm64")
    set(arch_64bit "arm64")
endif ()

file(ARCHIVE_EXTRACT INPUT "${bundle}" DESTINATION "${payload_dir}")

# Check that the payload holds everything the installer script references;
# otherwise the compiler only reports a missing source file without saying
# which name it expected.
foreach (expected IN ITEMS "${exe_name}" "${cli_exe_name}")
    if (NOT EXISTS "${payload_dir}/${expected}")
        file(GLOB payload_files RELATIVE "${payload_dir}" "${payload_dir}/*")
        message(FATAL_ERROR
                "BuildInstaller.cmake: ${expected} is not in the extracted payload; it contains: ${payload_files}")
    endif ()
endforeach ()

file(GLOB licenses "${payload_dir}/*-LICENSES.md")
list(LENGTH licenses license_count)
if (NOT license_count EQUAL 1)
    message(FATAL_ERROR "BuildInstaller.cmake: expected one LICENSES.md in ${payload_dir}, found ${license_count}")
endif ()

file(GLOB icons "${ARTIFACTS_DIR}/*.ico")
list(LENGTH icons icon_count)
if (NOT icon_count EQUAL 1)
    message(FATAL_ERROR "BuildInstaller.cmake: expected one generated .ico in ${ARTIFACTS_DIR}, found ${icon_count}")
endif ()

# Metadata comes from cmake/metadata.cmake, so the installer and the build
# cannot disagree about name, version, publisher or URL.
include("${project_dir}/cmake/metadata.cmake")
set(META_APP_VERSION "${META_VERSION_MAJOR}.${META_VERSION_MINOR}.${META_VERSION_PATCH}")
set(META_APP_URL "https://${META_APP_AUTHOR}.github.io/${META_PROJECT_NAME}")
if (NOT bundle_version STREQUAL META_APP_VERSION)
    message(FATAL_ERROR "BuildInstaller.cmake: ${bundle_name} is version ${bundle_version} but the source is ${META_APP_VERSION}")
endif ()

# Offer exactly the languages the application ships: a locale is added only if
# tray/translations contains a matching .ts file. Locales without an Inno Setup
# language file (Chinese) are left out; English is the base language.
set(setup_languages "")
set(language_candidates "cs:Czech" "de:German" "fr:French" "pt_BR:BrazilianPortuguese" "ru:Russian")
file(GLOB translation_files RELATIVE "${project_dir}/tray/translations" "${project_dir}/tray/translations/*.ts")
foreach (candidate IN LISTS language_candidates)
    string(REPLACE ":" ";" parts "${candidate}")
    list(GET parts 0 locale)
    list(GET parts 1 language_file)
    foreach (translation IN LISTS translation_files)
        if (translation MATCHES "_${locale}[_.]")
            string(APPEND setup_languages
                   "Name: \"${locale}\"; MessagesFile: \"compiler:Languages\\${language_file}.isl\"\n")
            break ()
        endif ()
    endforeach ()
endforeach ()
string(STRIP "${setup_languages}" SETUP_LANGUAGES)

configure_file(
    "${project_dir}/installer/syncthingtray.iss.in"
    "${BUILD_DIR}/syncthingtray.iss"
    @ONLY)

# Hosted Windows runners ship Inno Setup, so look for it before requiring an
# explicit INNO_SETUP_COMPILER. The variable also allows pinning a version.
find_program(INNO_SETUP_COMPILER NAMES ISCC.exe ISCC)
if (NOT INNO_SETUP_COMPILER)
    file(GLOB iscc_candidates "C:/Program Files (x86)/Inno Setup */ISCC.exe")
    if (iscc_candidates)
        list(SORT iscc_candidates)
        list(GET iscc_candidates -1 INNO_SETUP_COMPILER)
    endif ()
endif ()
if (NOT INNO_SETUP_COMPILER)
    message(FATAL_ERROR "BuildInstaller.cmake: Inno Setup compiler (ISCC.exe) not found; "
                        "install Inno Setup 6 or set INNO_SETUP_COMPILER")
endif ()

# Inno Setup's compiler does not split its command line on semicolons, so every
# value is passed on its own.
execute_process(
    COMMAND "${INNO_SETUP_COMPILER}"
        "/dSourceDir=${payload_dir}"
        "/dOutputDir=${output_dir}"
        "/dOutputBaseFilename=${base_name}-${META_APP_VERSION}-${archive_arch}_setup"
        "/dExeName=${exe_name}"
        "/dCliExeName=${cli_exe_name}"
        "/dLicenseFile=${licenses}"
        "/dIconFile=${icons}"
        "/dArchAllowed=${arch_allowed}"
        "/dArch64Bit=${arch_64bit}"
        "/dAppSuffix=${app_suffix}"
        "${BUILD_DIR}/syncthingtray.iss"
    RESULT_VARIABLE compile_result
    OUTPUT_VARIABLE compile_output
    ERROR_VARIABLE compile_error)
if (NOT compile_result EQUAL 0)
    message(FATAL_ERROR "BuildInstaller.cmake: Inno Setup compiler failed:\n${compile_output}${compile_error}")
endif ()

file(GLOB installers "${output_dir}/*.exe")
message(STATUS "Built installer(s): ${installers}")
