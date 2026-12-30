# source files
set(HEADER_FILES syncthingapplet.h settingsdialog.h)
set(SRC_FILES syncthingapplet.cpp settingsdialog.cpp)
set(WIDGETS_UI_FILES appearanceoptionpage.ui)
set(META_QUICK_GUI_OPTIONAL ON)
set(QML_MODULE_FILES)
foreach (PLASMOID_FILE ${PLASMOID_FILES})
    list(APPEND QML_SRC_FILES "../${PLASMOID_FILE}")
    if (PLASMOID_AS_QML_MODULE)
        list(APPEND QML_MODULE_FILES "../${PLASMOID_FILE}")
        get_filename_component(PLASMOID_FILE_NAME "${PLASMOID_FILE}" NAME)
        set_source_files_properties("../${PLASMOID_FILE}" PROPERTIES QT_RESOURCE_ALIAS "${PLASMOID_FILE_NAME}")
    endif ()
    set_source_files_properties("../${PLASMOID_FILE}" PROPERTIES HEADER_FILE_ONLY TRUE)
endforeach ()
foreach (PLASMOID_FILE ${PLASMOID_EXCLUDED_FILES})
    list(APPEND EXCLUDED_FILES "../${PLASMOID_FILE}")
endforeach ()
set(TS_FILES
    ../translations/${META_PROJECT_NAME}_de_DE.ts
    ../translations/${META_PROJECT_NAME}_cs_CZ.ts
    ../translations/${META_PROJECT_NAME}_zh_CN.ts
    ../translations/${META_PROJECT_NAME}_ru_RU.ts
    ../translations/${META_PROJECT_NAME}_fr_FR.ts
    ../translations/${META_PROJECT_NAME}_pt_BR.ts
    ../translations/${META_PROJECT_NAME}_en_US.ts)

# find qtutilities
find_package(${PACKAGE_NAMESPACE_PREFIX}qtutilities${CONFIGURATION_PACKAGE_SUFFIX_QTUTILITIES} 6.13.0 REQUIRED)
use_qt_utilities()

# find qtforkawesomequickimageprovider
find_package(${PACKAGE_NAMESPACE_PREFIX}qtquickforkawesome${CONFIGURATION_PACKAGE_SUFFIX_QTFORKAWESOME} 0.0.3 REQUIRED)
use_qt_quick_fork_awesome()

# check whether qtutilities supports DBus notifications
get_target_property(QT_UTILITIES_COMPILE_DEFINITIONS ${QT_UTILITIES_LIB} INTERFACE_COMPILE_DEFINITIONS)
list(FIND QT_UTILITIES_COMPILE_DEFINITIONS QT_UTILITIES_SUPPORT_DBUS_NOTIFICATIONS QT_UTILITIES_SUPPORT_DBUS_NOTIFICATIONS)
if (QT_UTILITIES_SUPPORT_DBUS_NOTIFICATIONS LESS 0)
    message(
        FATAL_ERROR
            "The provided build of Qt Utilities does not support D-Bus notifications which is required for the Plasmoid.")
endif ()

# find backend libraries
find_package(syncthingconnector ${META_APP_VERSION} REQUIRED)
use_syncthingconnector()
find_package(syncthingmodel ${META_APP_VERSION} REQUIRED)
use_syncthingmodel()
find_package(syncthingwidgets ${META_APP_VERSION} REQUIRED)
use_syncthingwidgets()

# link also explicitly against the following Qt modules
include(3rdParty)
list(APPEND ADDITIONAL_QT_MODULES Network Qml)
if (KF_MAJOR_VERSION GREATER_EQUAL 6)
    set(Config_MODULE_TARGETS ${KF_PACKAGE_PREFIX}::ConfigCore)
    list(APPEND ADDITIONAL_KF_MODULES Config)
    use_package(TARGET_NAME Plasma::Plasma PACKAGE_NAME Plasma PACKAGE_ARGS REQUIRED)
else ()
    list(APPEND ADDITIONAL_KF_MODULES Plasma)
endif ()

include(BasicConfig)
include(QtGuiConfig)
include(QtConfig)
include(WindowsResources)
include(LibraryTarget)
include(ConfigHeader)
include(AppUtilities)

# export some variable for further use in the overall plasmoid build script
set(META_TARGET_NAME
    "${META_TARGET_NAME}"
    PARENT_SCOPE)
set(META_TARGET_PREFIX
    "${TARGET_PREFIX}"
    PARENT_SCOPE)
set(META_TARGET_SUFFIX
    "${TARGET_SUFFIX}"
    PARENT_SCOPE)
set(META_APP_VERSION
    "${META_APP_VERSION}"
    PARENT_SCOPE)
set(META_ID "martchus.${META_TARGET_NAME}")
set(META_ID
    "${META_ID}"
    PARENT_SCOPE)
set(META_PROJECT_LICENSE
    "${META_PROJECT_LICENSE}"
    PARENT_SCOPE)

# convert meta-data file to JSON
if (KF_MAJOR_VERSION LESS 6)
    kcoreaddons_desktop_to_json("${META_TARGET_NAME}" "${PLASMOID_CONFIG_TARGET_FILE}" DESKTOP_TO_JSON_OUTPUT_DIR
                                "${PLASMOID_PACKAGE_DIR}")
endif ()

# set the library prefix so it doesn't start with "lib" and is rather prefixed with "martchus."
if (KF_MAJOR_VERSION GREATER_EQUAL 6)
    set_target_properties(${META_TARGET_NAME} PROPERTIES PREFIX "martchus.")
endif ()

# install appstream file
add_appstream_file()

# configure Qt Quick GUI
if (PLASMOID_AS_QML_MODULE)
    # add Qml module to expose QML files of Plasmoid and C++ plugin
    qt_policy(SET QTP0004 NEW)
    qt_add_qml_module(
        ${META_TARGET_NAME}
        URI
        "plasma.applet.${META_ID}"
        VERSION
        1.0
        RESOURCE_PREFIX
        "/qt/qml/"
        QML_FILES
        ${QML_MODULE_FILES}
        NO_PLUGIN)
    set_property(
        SOURCE "${CMAKE_CURRENT_BINARY_DIR}/${META_TARGET_NAME}_qmltyperegistrations.cpp"
        APPEND
        PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")
    target_include_directories(${META_TARGET_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
elseif (QUICK_GUI)
    # add Qml module to expose SyncthingApplet as singleton in consistency with tray/CMakeLists.txt
    qt_policy(SET QTP0004 NEW)
    qt_add_qml_module(
        ${META_TARGET_NAME}
        URI
        "Tray"
        VERSION
        1.0
        RESOURCE_PREFIX
        "/qt/qml/"
        NO_PLUGIN)
    set_property(
        SOURCE "${CMAKE_CURRENT_BINARY_DIR}/${META_TARGET_NAME}_qmltyperegistrations.cpp"
        APPEND
        PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")
endif ()
