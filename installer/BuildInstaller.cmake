# Builds a Windows installer from a build artifact, driving Inno Setup's
# compiler the same way everywhere it is used (CI and locally).
#
#   cmake -DARTIFACTS_DIR=<dir> -DBUILD_DIR=<build dir> \
#         -DBASE_NAME=syncthingtray -DARCHIVE_ARCH=x86_64-w64-mingw32 \
#         -DEXE_NAME=syncthingtray.exe -P installer/BuildInstaller.cmake
#
# Optional variables: CLI_EXE_NAME, APP_SUFFIX, ARCH_ALLOWED, ARCH_64_BIT.
# Every artifact (unpacked payload, generated script, installer) stays inside
# BUILD_DIR. Only the Inno Setup compiler itself is Windows-only; everything up
# to that point can be exercised on any host.

cmake_minimum_required(VERSION 3.21)

foreach (required IN ITEMS ARTIFACTS_DIR BUILD_DIR BASE_NAME ARCHIVE_ARCH EXE_NAME)
    if (NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
        message(FATAL_ERROR "BuildInstaller.cmake: ${required} must be set")
    endif ()
endforeach ()

# Inno Setup resolves relative paths in the script against the script's own
# location, not the caller's working directory, so everything handed to it is
# made absolute here. In script mode there is no binary directory, so relative
# paths are resolved against the invocation directory, which is what a local
# run expects.
get_filename_component(_base_dir "${CMAKE_BINARY_DIR}" ABSOLUTE)
get_filename_component(ARTIFACTS_DIR "${ARTIFACTS_DIR}" ABSOLUTE BASE_DIR "${_base_dir}")
get_filename_component(BUILD_DIR "${BUILD_DIR}" ABSOLUTE BASE_DIR "${_base_dir}")

set(payload_dir "${BUILD_DIR}/payload")
set(output_dir "${BUILD_DIR}/installer")
file(MAKE_DIRECTORY "${payload_dir}" "${output_dir}")

# The build job uploads the release ZIP (*.exe.zip, holding the binaries
# directly) and the icon it generated for the executable in the same artifact.
file(GLOB bundles "${ARTIFACTS_DIR}/*.exe.zip")
list(LENGTH bundles bundle_count)
if (NOT bundle_count EQUAL 1)
    message(FATAL_ERROR
            "BuildInstaller.cmake: expected one release ZIP in ${ARTIFACTS_DIR}, found ${bundle_count}")
endif ()
get_filename_component(bundle "${bundles}" ABSOLUTE)
file(ARCHIVE_EXTRACT INPUT "${bundle}" DESTINATION "${payload_dir}")

file(GLOB licenses "${payload_dir}/*-LICENSES.md")
list(LENGTH licenses license_count)
if (NOT license_count EQUAL 1)
    message(FATAL_ERROR
            "BuildInstaller.cmake: expected one LICENSES.md in ${payload_dir}, found ${license_count}")
endif ()

# Check that the payload actually holds the executables the script will
# reference; otherwise the compiler only reports a missing source file without
# saying which name it expected.
foreach (executable IN ITEMS EXE_NAME CLI_EXE_NAME)
    if (NOT DEFINED ${executable} OR "${${executable}}" STREQUAL "")
        continue ()
    endif ()
    if (NOT EXISTS "${payload_dir}/${${executable}}")
        file(GLOB payload_files RELATIVE "${payload_dir}" "${payload_dir}/*")
        message(FATAL_ERROR
                "BuildInstaller.cmake: ${executable}=${${executable}} is not in the extracted payload; "
                "it contains: ${payload_files}")
    endif ()
endforeach ()

file(GLOB_RECURSE icons "${ARTIFACTS_DIR}/*.ico")
list(LENGTH icons icon_count)
if (NOT icon_count EQUAL 1)
    message(FATAL_ERROR
            "BuildInstaller.cmake: expected one generated .ico in ${ARTIFACTS_DIR}, found ${icon_count}")
endif ()

# Metadata comes from cmake/metadata.cmake, so the installer and the build
# cannot disagree about name, version, publisher or URL.
set(OUTPUT_DIR "${BUILD_DIR}")
include("${CMAKE_CURRENT_LIST_DIR}/GenerateSetupScript.cmake")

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
set(setup_command
    "${INNO_SETUP_COMPILER}"
    "/dSourceDir=${payload_dir}"
    "/dOutputDir=${output_dir}"
    "/dOutputBaseFilename=${BASE_NAME}-${META_APP_VERSION}-${ARCHIVE_ARCH}_setup"
    "/dExeName=${EXE_NAME}"
    "/dLicenseFile=${licenses}"
    "/dIconFile=${icons}"
    "/dArchAllowed=${ARCH_ALLOWED}"
    "/dArch64Bit=${ARCH_64_BIT}"
    "/dAppSuffix=${APP_SUFFIX}")
if (DEFINED CLI_EXE_NAME AND NOT CLI_EXE_NAME STREQUAL "")
    list(APPEND setup_command "/dCliExeName=${CLI_EXE_NAME}")
endif ()
list(APPEND setup_command "${OUTPUT_DIR}/syncthingtray.iss")

execute_process(
    COMMAND ${setup_command}
    RESULT_VARIABLE compile_result
    OUTPUT_VARIABLE compile_output
    ERROR_VARIABLE compile_error)
if (NOT compile_result EQUAL 0)
    message(FATAL_ERROR "BuildInstaller.cmake: Inno Setup compiler failed:\n${compile_output}${compile_error}")
endif ()

file(GLOB installers "${output_dir}/*.exe")
message(STATUS "Built installer(s): ${installers}")
