import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material
import QtQuick.Dialogs

import QtUtilities
import Main

StackView {
    id: stackView
    Layout.fillWidth: true
    Layout.fillHeight: true
    initialItem: Page {
        id: appSettingsPage

        title: hasUnsavedChanges ? qsTr("%1 - changes not saved yet").arg(mainTitle) : mainTitle
        Layout.fillWidth: true
        Layout.fillHeight: true

        CustomListView {
            id: listView
            anchors.fill: parent
            model: ListModel {
                id: model
                ListElement {
                    key: "connection"
                    label: qsTr("Connection to Syncthing backend")
                    title: qsTr("Configure connection with the Syncthing backend")
                    category: qsTr("Configuration")
                    iconName: "link"
                }
                ListElement {
                    key: "launcher"
                    label: qsTr("Execution of Syncthing backend")
                    title: qsTr("Configure how to run the Syncthing backend")
                    category: qsTr("Configuration")
                    iconName: "terminal"
                }
                ListElement {
                    key: "tweaks"
                    label: qsTr("Tweaks")
                    title: qsTr("Configure details of the app's behavior")
                    category: qsTr("Configuration")
                    iconName: "cogs"
                }
                ListElement {
                    callback: () => stackView.push("ErrorsPage.qml", {}, StackView.PushTransition)
                    label: qsTr("Syncthing notifications/errors")
                    category: qsTr("Diagnostics")
                    iconName: "exclamation-triangle"
                }
                ListElement {
                    callback: () => stackView.push("InternalErrorsPage.qml", {}, StackView.PushTransition)
                    label: qsTr("Log of Syncthing API errors")
                    category: qsTr("Diagnostics")
                    iconName: "exclamation-circle"
                }
                ListElement {
                    callback: () => QuickUI.showStats(stackView)
                    label: qsTr("Statistics")
                    category: qsTr("Diagnostics")
                    iconName: "area-chart"
                }
                ListElement {
                    label: qsTr("Save support bundle")
                    functionName: "saveSupportBundle"
                    category: qsTr("Diagnostics")
                    iconName: "user-md"
                }
                ListElement {
                    functionName: "checkSettings"
                    callback: (availableSettings) => stackView.push("ImportPage.qml", {availableSettings: availableSettings}, StackView.PushTransition)
                    label: qsTr("Import selected settings/secrets/data of app and backend")
                    category: qsTr("Backup")
                    iconName: "download"
                }
                ListElement {
                    functionName: "exportSettings"
                    label: qsTr("Export all settings/secrets/data of app and backend")
                    category: qsTr("Backup")
                    iconName: "floppy-o"
                }
                ListElement {
                    callback: () => stackView.push("HomeDirPage.qml", {}, StackView.PushTransition)
                    label: qsTr("Move Syncthing home directory")
                    category: qsTr("Maintenance actions")
                    iconName: "folder-open-o"
                }
                ListElement {
                    callback: () => App.cleanSyncthingHomeDirectory()
                    label: qsTr("Clean Syncthing home directory")
                    title: qsTr("Removes the migrated database of Syncthing v1")
                    category: qsTr("Maintenance actions")
                    iconName: "eraser"
                }
                ListElement {
                    callback: () => deleteLogFileDialog.open()
                    label: qsTr("Clear log file")
                    title: qsTr("Disables persistent logging and removes the log file")
                    category: qsTr("Maintenance actions")
                    iconName: "trash-o"
                }
            }
            delegate: CustomDelegate {
                width: listView.width
                labelText: modelData.label
                iconName: modelData.iconName
                onClicked: {
                    if (modelData.key.length > 0) {
                        appSettingsPage.openNestedSettings(modelData.title, modelData.key);
                    } else if (modelData.functionName.length > 0) {
                        appSettingsPage.initiateBackup(modelData.functionName, modelData.callback);
                    } else if (modelData.callback !== undefined) {
                        modelData.callback();
                    }
                }
                required property var modelData
            }
            section.property: "category"
            section.delegate: SectionHeader {
            }
        }

        FileDialog {
            id: backupFileDialog
            fileMode: appSettingsPage.currentBackupFunction === "exportSettings" || appSettingsPage.currentBackupFunction === "saveSupportBundle"
                      ? FileDialog.SaveFile : FileDialog.OpenFile
            onAccepted: App[appSettingsPage.currentBackupFunction](backupFileDialog.selectedFile, appSettingsPage.currentBackupCallback)
        }

        FolderDialog {
            id: backupFolderDialog
            onAccepted: App[appSettingsPage.currentBackupFunction](backupFolderDialog.selectedFolder, appSettingsPage.currentBackupCallback)
        }

        CustomDialog {
            id: deleteLogFileDialog
            title: meta.title
            contentItem: Label {
                Layout.fillWidth: true
                text: qsTr("Do you really want to delete the persistent log file?")
                wrapMode: Text.WordWrap
            }
            onAccepted: App.clearLogfile()
        }

        property alias listView: listView
        property alias backupFileDialog: backupFileDialog
        property alias backupFolderDialog: backupFolderDialog
        property string currentBackupFunction
        property var currentBackupCallback

        function initiateBackup(functionName, callback) {
            const tweaks = App.settings.tweaks;
            appSettingsPage.currentBackupFunction = functionName;
            appSettingsPage.currentBackupCallback = callback;
            if (tweaks.exportDir?.length > 0 && (functionName === "exportSettings" || functionName === "saveSupportBundle")) {
                return App[functionName]("", callback);
            }
            return tweaks.importExportAsArchive || functionName === "saveSupportBundle" ? backupFileDialog.open() : backupFolderDialog.open();
        }

        function openNestedSettings(title, key) {
            if (appSettingsPage.config[key] === undefined) {
                appSettingsPage.config[key] = {};
            }
            stackView.push("ObjectConfigPage.qml", {
                               title: title,
                               parentPage: appSettingsPage,
                               configObject: Qt.binding(() => appSettingsPage.config[key]),
                               specialEntries: appSettingsPage.specialEntries[key] ?? [],
                               specialEntriesByKey: appSettingsPage.specialEntries,
                               specialEntriesOnly: true,
                               stackView: stackView,
                               actions: appSettingsPage.actions},
                           StackView.PushTransition)
        }

        property string mainTitle: qsTr("App settings")
        property var config: App.settings
        property bool hasUnsavedChanges: false
        readonly property var specialEntries: ({
            connection: [
                {key: "useLauncher", type: "boolean", label: qsTr("Automatic"), statusText: qsTr("Connect to the Syncthing backend launched via this app and disregard the manual settings below"), category: qsTr("General")},
                {key: "advanced", label: qsTr("Advanced")},
                {key: "pauseOnMeteredConnection", type: "boolean", defaultValue: false, label: qsTr("On metered network connection"), statusText: Qt.binding(() => App.meteredStatus), category: qsTr("Pause devices, discovery and relaying")},
                {key: "pauseOnBatterySaving", type: "boolean", defaultValue: false, label: qsTr("On battery saving mode"), statusText: Qt.binding(() => App.batterySavingStatus)},
                {key: "pauseOnBattery", type: "boolean", defaultValue: false, label: qsTr("On battery"), statusText: Qt.binding(() => App.onBatteryStatus)},
                {key: "pauseOnBatteryMinPercentage", type: "range", from: 0, to: 100, suffix: " %", defaultValue: 100, label: qsTr("Battery percentage under")},
                {key: "syncthingUrl", label: qsTr("Syncthing URL"), category: qsTr("Manual connection settings")},
                {key: "apiKey", label: qsTr("API key"), inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase},
                {key: "httpsCertPath", label: qsTr("HTTPs certificate path"), type: "filepath"},
                {key: "httpAuth", label: qsTr("HTTP authentication")},
            ],
            advanced: [
                {key: "requestTimeout", label: qsTr("Transfer timeout"), desc: qsTr("The timeout for normal requests via the REST-API in milliseconds. Set to 0 for no limit."), helpUrl: "", category: qsTr("Timeouts")},
                {key: "longPollingTimeout", label: qsTr("Long polling timeout/interval"), desc: qsTr("The timeout for event API requests using long polling in milliseconds. Set to 0 to use the default limit of Syncthing."), helpUrl: ""},
                {key: "trafficPollInterval", label: qsTr("Poll interval for traffic"), desc: qsTr("The poll interval for traffic statistics in milliseconds."), helpUrl: "", category: qsTr("Polling")},
                {key: "devStatsPollInterval", label: qsTr("Poll interval for device statistics"), desc: qsTr("The poll interval for device statistics in milliseconds."), helpUrl: ""},
                {key: "errorsPollInterval", label: qsTr("Poll interval for errors"), desc: qsTr("The poll interval for errors in milliseconds."), helpUrl: ""},
                {key: "reconnectInterval", label: qsTr("Re-connect interval"), desc: qsTr("The interval for re-connect attempts in milliseconds."), helpUrl: ""},
                {key: "diskEventLimit", label: qsTr("Limit for recent changes"), desc: qsTr("The maximum number of recent changes to query/buffer."), helpUrl: "", category: qsTr("Miscellaneous")},
                {key: "localPath", type: "filepath", label: qsTr("Local path"), desc: qsTr("The path to the Unix domain socket when setting the Syncthing URL to \"unix+http://…\"."), helpUrl: ""},
                {key: "specialEntriesOnly", value: true},
            ],
            httpAuth: [
                {key: "enabled", label: qsTr("Enabled")},
                {key: "userName", label: qsTr("Username")},
                {key: "password", label: qsTr("Password"), inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase},
            ],
            launcher: [
                {key: "run", label: qsTr("Run Syncthing"), statusText: Qt.binding(() => App.syncthingRunningStatus), category: qsTr("General")},
                {key: "startOnBoot", type: "boolean", cond: () => Qt.platform.os === "android", defaultValue: false, label: qsTr("Start on boot"), statusText: qsTr("Start the Syncthing service automatically when the device boots")},
                {key: "guiUrl", type: "readonly", label: qsTr("URL for GUI and API access"), defaultValue: "", statusText: Qt.binding(() => App.syncthingGuiUrl.toString() || qsTr("n/a"))},
                {key: "stopOnMetered", label: qsTr("On metered network connection"), category: qsTr("Stop automatically"), statusText: Qt.binding(() => App.meteredStatus)},
                {key: "stopOnBatterySaving", label: qsTr("On battery saving mode"), statusText: Qt.binding(() => App.batterySavingStatus)},
                {key: "stopOnBattery", label: qsTr("On battery"), statusText: Qt.binding(() => App.onBatteryStatus)},
                {key: "stopOnBatteryMinPercentage", type: "range", from: 0, to: 100, suffix: " %", defaultValue: 100, label: qsTr("Battery percentage under")},
                {key: "logLevel", label: qsTr("Log level"), type: "options", category: qsTr("Logging"), options: [
                    {value: "debug", label: qsTr("Debug")},
                    {value: "info", label: qsTr("Info")},
                    {value: "warning", label: qsTr("Warning")},
                    {value: "error", label: qsTr("Error")},
                ]},
                {key: "openLogs", label: qsTr("Open logs"), statusText: qsTr("Show Syncthing logs since app startup"), defaultValue: () => stackView.push("LogPage.qml", {}, StackView.PushTransition)},
                {key: "writeLogFile", label: qsTr("Write persistent log file"), statusText: qsTr("Write a persistent log file into the app directory")},
                {key: "openPersistentLogs", label: qsTr("Open persistent logs"), statusText: qsTr("Open persistent log file externally"), defaultValue: () => App.openSyncthingLogFile()},
                {key: "flushPersistentLogs", label: qsTr("Flush persistent logs"), statusText: qsTr("Flush persistent log file immediately"), defaultValue: () => App.flushLogfile()},
                {key: "exePath", type: "filepath", label: qsTr("External executable"), helpUrl: "", desc: qsTr("Start an external executable instead of using the built-in version of Syncthing. When empty, the built-in version of Syncthing is used."), category: qsTr("Advanced")},
            ],
            tweaks: [
                {key: "importExportAsArchive", type: "boolean", defaultValue: false, label: qsTr("Import/export archive"), statusText: qsTr("Import and export to/from a Zip archive"), category: qsTr("Import/export")},
                {key: "importExportEncryptionPassword", type: "string", inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase, defaultValue: "", label: qsTr("Import/export password"), statusText: qsTr("Encrypt/decrypt data via AES-256 when exporting/importing to archive")},
                {key: "exportDir", type: "folderpath", defaultValue: "", label: qsTr("Export path"), statusText: qsTr("Save exports and support bundles under fix location")},
                {key: "useUnixDomainSocket", type: "boolean", defaultValue: false, label: qsTr("Use Unix domain socket"), statusText: qsTr("Reduces communication overhead and makes Syncthing API and web GUI inaccessible to other apps, applied after restart"), category: qsTr("Backend")},
                {key: "connectionLogging", type: "boolean", defaultValue: false, label: qsTr("Log API requests and events"), statusText: qsTr("Helps debugging the interaction between UI and backend with logcat"), category: qsTr("Backend")},
                {key: "closePreference", label: qsTr("Close preference"), type: "options", category: qsTr("Interface"), options: [
                    {value: "", label: qsTr("Ask")},
                    {value: "background", label: qsTr("Keep Syncthing in background")},
                    {value: "shutdown", label: qsTr("Shut Syncthing down")},
                ]},
                {key: "syncthingIconsVisible", type: "boolean", defaultValue: true, label: qsTr("Show Syncthing icons"), statusText: qsTr("Disable for a cleaner UI")},
            ]
        })

        function resetHasUnsavedChanges() {
            for (let i = 0, count = depth; i !== count; ++i) {
                const item = stackView.get(i);
                if (item.hasUnsavedChanges) {
                    item.hasUnsavedChanges = false;
                }
            }
            appSettingsPage.hasUnsavedChanges = false;
        }

        property list<Action> actions: [
            Action {
                id: discardAction
                text: qsTr("Discard changes")
                icon.source: QuickUI.faUrlBase + "undo"
                icon.name: "edit-undo"
                enabled: stackView.depth === 1 && appSettingsPage.hasUnsavedChanges
                onTriggered: {
                    appSettingsPage.config = App.settings;
                    appSettingsPage.resetHasUnsavedChanges();
                }
            },
            Action {
                text: qsTr("Apply")
                icon.source: QuickUI.faUrlBase + "check"
                icon.name: "dialog-ok-apply"
                onTriggered: {
                    const cfg = App.settings;
                    for (let i = 0, count = model.count; i !== count; ++i) {
                        const entryKey = model.get(i).key;
                        if (entryKey.length > 0) {
                            cfg[entryKey] = appSettingsPage.config[entryKey];
                        }
                    }
                    App.settings = cfg;
                    appSettingsPage.resetHasUnsavedChanges();
                    return true;
                }
            }
        ]
    }
}
