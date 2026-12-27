import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material
import QtQuick.Dialogs
import Qt.labs.qmlmodels

import QtUtilities
import Main

DelegateChooser {
    id: chooser
    role: "type"
    DelegateChoice {
        roleValue: "readonly"
        ItemDelegate {
            width: chooser.width
            contentItem: RowLayout {
                ColumnLayout {
                    Layout.fillWidth: true
                    enabled: modelData.enabled ?? true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        Layout.fillWidth: true
                        elide: Text.ElideMiddle
                        font.weight: Font.Light
                        textFormat: Text.PlainText
                        wrapMode: Text.WordWrap
                        Component.onCompleted: text = modelData.statusText ?? displayText(modelData.value, modelData.inputMethodHints)
                    }
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                IconOnlyButton {
                    text: qsTr("Copy")
                    icon.source: QuickUI.faUrlBase + "files-o"
                    onClicked: SyncthingModels.copyText(copyText)
                    Component.onCompleted: copyText = modelData.statusText ?? modelData.value.toString()
                    property string copyText: ""
                }
                HelpButton {
                    configCategory: objectConfigPage.configCategory
                }
            }
            required property var modelData
        }
    }
    DelegateChoice {
        roleValue: "string"
        ItemDelegate {
            width: chooser.width
            contentItem: RowLayout {
                ColumnLayout {
                    Layout.fillWidth: true
                    enabled: modelData.enabled ?? true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        Layout.fillWidth: true
                        text: displayText(modelData.value, modelData.inputMethodHints)
                        elide: Text.ElideMiddle
                        font.weight: Font.Light
                    }
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                HelpButton {
                    id: helpButton
                    configCategory: objectConfigPage.configCategory
                }
            }
            onClicked: stringDlg.visible = true
            EditTextFieldDialog {
                id: stringDlg
                helpButton: helpButton
            }
            required property var modelData
            property alias dialog: stringDlg
        }
    }
    DelegateChoice {
        roleValue: "deviceid"
        ItemDelegate {
            width: chooser.width
            contentItem: RowLayout {
                ColumnLayout {
                    Layout.fillWidth: true
                    enabled: modelData.enabled ?? true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                    }
                    Label {
                        Layout.fillWidth: true
                        text: modelData.value ?? ""
                        elide: Text.ElideMiddle
                        font.weight: Font.Light
                    }
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                HelpButton {
                    id: deviceIdHelpButton
                    configCategory: objectConfigPage.configCategory
                }
            }
            onClicked: (modelData.enabled ?? true) ? deviceIdDlg.visible = true : QuickUI.performHapticFeedback()
            CustomDialog {
                id: deviceIdDlg
                title: modelData.label
                standardButtons: objectConfigPage.standardButtons
                contentItem: ColumnLayout {
                    GridLayout {
                        columns: deviceIdDlg.width > 550 ? 2 : 1
                        ComboBox {
                            id: editedDeviceIdValue
                            Layout.fillWidth: true
                            focus: true
                            enabled: modelData?.enabled ?? true
                            editable: true
                            onAccepted: deviceIdDlg.accept()
                        }
                        RowLayout {
                            IconOnlyButton {
                                text: qsTr("Clear")
                                enabled: modelData.enabled ?? true
                                icon.source: QuickUI.faUrlBase + "undo"
                                onClicked: {
                                    editedDeviceIdValue.currentIndex = -1;
                                    editedDeviceIdValue.editText = "";
                                }
                            }
                            IconOnlyButton {
                                text: qsTr("Refresh list of devices")
                                icon.source: QuickUI.faUrlBase + "refresh"
                                onClicked: deviceIdDlg.refreshDeviceList()
                            }
                            CopyPasteButtons {
                                edit: editedDeviceIdValue
                                textProperty: "editText"
                            }
                        }
                    }
                    RowLayout {
                        id: devideIdInfo
                        ForkAwesomeIcon {
                            iconName: devideIdInfo.isIdOk ? "check" : "exclamation-triangle"
                        }
                        Label {
                            text: devideIdInfo.isIdValid ? (devideIdInfo.isIdExisting ? qsTr("This device has already been added!") : qsTr("The device ID looks valid.")) : qsTr("The entered device ID looks invalid!")
                        }
                        property bool isIdValid: editedDeviceIdValue.editText.match(validIdRegex)
                        property bool isIdExisting: (modelData?.enabled ?? true) && SyncthingModels.hasDevice(editedDeviceIdValue.editText)
                        property bool isIdOk: isIdValid && !isIdExisting
                        property var validIdRegex: /^[0-9A-z]{7}(-[0-9A-z]{7}){7}$/
                    }
                }
                onAboutToShow: {
                    deviceIdDlg.refreshDeviceList();
                    editedDeviceIdValue.currentIndex = -1;
                    editedDeviceIdValue.editText = modelData.value ?? "";
                }
                onAccepted: objectConfigPage.updateValue(modelData.index, modelData.key, editedDeviceIdValue.editText)
                onRejected: editedDeviceIdValue.editText = objectConfigPage.configObject[modelData.key]
                onHelpRequested: deviceIdHelpButton.clicked()
                function refreshDeviceList() {
                    SyncthingModels.requestFromSyncthing("GET", "system/discovery", {}, (res, error) => {
                                                 const currentIndex = editedDeviceIdValue.currentIndex;
                                                 const currentText = editedDeviceIdValue.editText;
                                                 editedDeviceIdValue.model = Object.keys(res);
                                                 editedDeviceIdValue.currentIndex = currentIndex;
                                                 editedDeviceIdValue.editText = currentText;
                                             });
                }
            }
            required property var modelData
            property alias dialog: deviceIdDlg
        }
    }
    DelegateChoice {
        roleValue: "options"
        ItemDelegate {
            width: chooser.width
            contentItem: RowLayout {
                ColumnLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        Layout.fillWidth: true
                        text: optionsValue.editText // `${optionsValue.editText} (${modelData.value})`
                        elide: Text.ElideMiddle
                        font.weight: Font.Light
                    }
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                HelpButton {
                    id: optionsHelpButton
                    configCategory: objectConfigPage.configCategory
                }
            }
            onClicked: optionsDlg.visible = true
            CustomDialog {
                id: optionsDlg
                title: modelData.label
                standardButtons: objectConfigPage.standardButtons
                contentItem: ScrollView {
                    id: optionsScrollView
                    leftPadding: 10
                    rightPadding: 10
                    contentWidth: optionsScrollView.availableWidth
                    ColumnLayout {
                        id: optionsDlgLayout
                        width: optionsScrollView.availableWidth - optionsScrollView.effectiveScrollBarWidth
                        ComboBox {
                            id: optionsValue
                            Layout.fillWidth: true
                            model: modelData.options
                            focus: true
                            editable: true
                            valueRole: "value"
                            textRole: "label"
                            enabled: modelData?.enabled ?? true
                            onAccepted: optionsDlg.accept()
                            Component.onCompleted: {
                                //popup.popupType = Utils.popupType;
                                editText = textOfValue(modelData.value);
                                currentIndex = indexOfValue(modelData.value);
                            }
                            readonly property var currentOption: modelData.options.get(optionsValue.currentIndex)
                            readonly property string currentValueOrEditText: {
                                const currentOption = optionsValue.currentOption;
                                return (currentOption?.label === optionsValue.editText) ? currentOption?.value : optionsValue.editText;
                            }
                            function textOfValue(value) {
                                const displayText = optionsValue.textAt(optionsValue.indexOfValue(value));
                                return displayText.length === 0 ? value : displayText;
                            }
                        }
                        Label {
                            id: optionsHelpLabel
                            Layout.fillWidth: true
                            textFormat: Text.RichText
                            wrapMode: Text.WordWrap
                            visible: text.length > 0
                            text: {
                                const currentOption = optionsValue.currentOption;
                                return (currentOption?.label === optionsValue.editText) ? (currentOption?.desc ?? "") : qsTr("A custom value has been entered.");
                            }
                        }
                    }
                }
                onAccepted: {
                    const changeHandler = modelData.onChanged;
                    objectConfigPage.updateValue(modelData.index, modelData.key, optionsValue.currentValueOrEditText);
                    if (typeof changeHandler === "function") {
                        changeHandler(objectConfigPage.configObject);
                    }
                }
                onRejected: optionsValue.editText = optionsValue.textOfValue(objectConfigPage.configObject[modelData.key])
                onHelpRequested: optionsHelpButton.clicked()
            }
            required property var modelData
            property alias dialog: optionsDlg
        }
    }
    DelegateChoice {
        roleValue: "devices"
        ItemDelegate {
            id: devicesDelegate
            width: chooser.width
            contentItem: ColumnLayout {
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                    }
                    ArrayElementButtons {
                        page: objectConfigPage
                        rowData: modelData
                    }
                    HelpButton {
                        id: devicesHelpButton
                        configCategory: objectConfigPage.configCategory
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Repeater {
                        model: devicesDelegate.devicesModel
                        ItemDelegate {
                            id: deviceEntry
                            Layout.fillWidth: true
                            contentItem: RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    id: deviceNameOrIdLabel
                                    Layout.fillWidth: true
                                    text: SyncthingData.connection.deviceNameOrId(modelData.deviceID)
                                    textFormat: Text.PlainText
                                    elide: Text.ElideMiddle
                                    font.weight: Font.Light
                                }
                                Switch {
                                    id: deviceSwitch
                                    checked: devicesDelegate.isDeviceEnabled(modelData.deviceID)
                                    onCheckedChanged: devicesDelegate.setDeviceEnabled(modelData.deviceID, deviceSwitch.checked)
                                }
                                IconOnlyButton {
                                    id: encryptionButton
                                    text: deviceEntry.isEncryptionEnabled ? qsTr("Change encryption password") : qsTr("Set encryption password")
                                    enabled: deviceSwitch.checked
                                    icon.source: QuickUI.faUrlBase + (deviceEntry.isEncryptionEnabled ? "lock" : "unlock")
                                    onClicked: encryptionPasswordDlg.open()
                                }
                                CustomDialog {
                                    id: encryptionPasswordDlg
                                    title: qsTr("Set encryption password for sharing with \"%1\"").arg(deviceNameOrIdLabel.text)
                                    standardButtons: objectConfigPage.standardButtons
                                    contentItem: RowLayout {
                                        TextField {
                                            id: encryptionKeyValue
                                            Layout.fillWidth: true
                                            text: modelData.encryptionPassword
                                            placeholderText: qsTr("If untrusted, enter encryption password")
                                            onAccepted: encryptionKeyDlg.accept()
                                        }
                                        CopyPasteButtons {
                                            edit: encryptionKeyValue
                                        }
                                    }
                                    onAccepted: {
                                        deviceEntry.isEncryptionEnabled = encryptionKeyValue.text.length > 0;
                                        devicesDelegate.setDeviceProperty(modelData.deviceID, "encryptionPassword", encryptionKeyValue.text);
                                    }
                                    onRejected: encryptionKeyValue.text = Qt.binding(() => modelData.encryptionPassword)
                                    onHelpRequested: QuickUI.requestOpeningUrl("https://docs.syncthing.net/users/untrusted.html")
                                }
                            }
                            onClicked: deviceSwitch.toggle()
                            required property var modelData
                            property bool isEncryptionEnabled: modelData.encryptionPassword?.length > 0
                        }
                    }
                }
            }
            required property var modelData
            property var devicesModel: {
                const devices = [];
                const idsToSelect = modelData.selectIds;
                const sharedDevices = objectConfigPage.configObject[modelData.key];
                const myId = SyncthingData.connection.myId;
                if (typeof idsToSelect === "object") {
                    for (const idToSelect of idsToSelect) {
                        if (idToSelect !== myId) {
                            sharedDevices.push({deviceID: idToSelect, encryptionPassword: "", introducedBy: ""});
                        }
                    }
                }
                for (const sharedDev of sharedDevices) {
                    if (sharedDev.deviceID !== myId) {
                        devices.push(sharedDev);
                    }
                }
                const otherDevices = SyncthingData.connection.deviceIds;
                for (const otherDevID of otherDevices) {
                    if (otherDevID !== myId && devices.find((existingDev) => existingDev.deviceID === otherDevID) === undefined) {
                        devices.push({deviceID: otherDevID, encryptionPassword: "", introducedBy: ""});
                    }
                }
                return devices;
            }
            function findDevice(deviceID) {
                return objectConfigPage.configObject[modelData.key].find((device) => device.deviceID === deviceID);
            }
            function isDeviceEnabled(deviceID) {
                return findDevice(deviceID) !== undefined;
            }
            function setDeviceEnabled(deviceID, enabled) {
                const devices = objectConfigPage.configObject[modelData.key];
                const index = devices.findIndex((device) => device.deviceID === deviceID);
                if (enabled && index < 0) {
                    devices.push({deviceID: deviceID, encryptionPassword: "", introducedBy: ""});
                    objectConfigPage.hasUnsavedChanges = true;
                } else if (!enabled && index >= 0) {
                    devices.splice(index, 1);
                    objectConfigPage.hasUnsavedChanges = true;
                }
            }
            function setDeviceProperty(deviceID, key, value) {
                const device = findDevice(deviceID);
                if (device !== undefined) {
                    device[key] = value;
                    objectConfigPage.hasUnsavedChanges = true;
                }
            }
        }
    }
    DelegateChoice {
        roleValue: "number"
        ItemDelegate {
            width: chooser.width
            contentItem: RowLayout {
                ColumnLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        Layout.fillWidth: true
                        text: displayText(modelData.value, modelData.inputMethodHints)
                        elide: Text.ElideMiddle
                        font.weight: Font.Light
                    }
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                HelpButton {
                    id: numberHelpButton
                    configCategory: objectConfigPage.configCategory
                }
            }
            onClicked: numberDlg.visible = true
            EditNumericFieldDialog {
                id: numberDlg
                helpButton: numberHelpButton
            }
            required property var modelData
            property alias dialog: numberDlg
        }
    }
    DelegateChoice {
        roleValue: "range"
        ItemDelegate {
            width: chooser.width
            contentItem: RowLayout {
                ColumnLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Slider {
                            id: rangeSlider
                            Layout.fillWidth: true
                            from: modelData.from
                            stepSize: modelData.stepSize ?? 1.0
                            to: modelData.to
                            value: modelData.value
                            onValueChanged: objectConfigPage.updateValue(modelData.index, modelData.key, rangeSlider.value)
                        }
                        Label {
                            id: rangeLabel
                            text: rangeSlider.value.toString() + (modelData.suffix ?? "")
                        }
                    }
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                HelpButton {
                    id: rangeHelpButton
                    configCategory: objectConfigPage.configCategory
                }
            }
            onClicked: rangeDlg.visible = true
            EditNumericFieldDialog {
                id: rangeDlg
                helpButton: rangeHelpButton
            }
            required property var modelData
            property alias dialog: rangeDlg
            property alias slider: rangeSlider
            property alias labelText: rangeLabel.text
        }
    }
    DelegateChoice {
        roleValue: "object"
        ItemDelegate {
            width: chooser.width
            contentItem: RowLayout {
                Label {
                    id: objNameLabel
                    Layout.fillWidth: true
                    text: modelData.label
                    elide: Text.ElideMiddle
                    font.weight: Font.Medium
                    wrapMode: Text.WordWrap
                    readonly property int modelIndex: modelData.index
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                HelpButton {
                    configCategory: objectConfigPage.configCategory
                }
            }
            onClicked: {
                const currentPath = objectConfigPage.path;
                const configObject = objectConfigPage.configObject;
                const pathKey = Array.isArray(configObject) ? "*" : modelData.key;
                const neestedPath = currentPath.length > 0 ? `${currentPath}.${pathKey}` : pathKey;
                objectConfigPage.stackView.push("ObjectConfigPage.qml", {
                                                    title: objNameLabel.text,
                                                    configObject: configObject[modelData.key],
                                                    parentObject: configObject,
                                                    isDangerous: objectConfigPage.isDangerous,
                                                    readOnly: objectConfigPage.readOnly,
                                                    stackView: objectConfigPage.stackView,
                                                    parentPage: objectConfigPage,
                                                    objectNameLabel: objNameLabel,
                                                    path: neestedPath,
                                                    helpUrl: modelData.helpUrl ?? "",
                                                    itemLabel: modelData.itemLabel ?? "",
                                                    configTemplates: objectConfigPage.configTemplates,
                                                    specialEntries: objectConfigPage.specialEntriesByKey[neestedPath] ?? [],
                                                    specialEntriesByKey: objectConfigPage.specialEntriesByKey ?? {},
                                                    pageWindow: objectConfigPage.pageWindow,
                                                },
                                                StackView.PushTransition)
            }
            required property var modelData
        }
    }
    DelegateChoice {
        roleValue: "boolean"
        ItemDelegate {
            width: chooser.width
            onClicked: booleanSwitch.toggle()
            contentItem: RowLayout {
                ColumnLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        elide: Text.ElideMiddle
                        font.weight: Font.Light
                        wrapMode: Text.WordWrap
                        Component.onCompleted: text = modelData.statusText ?? ""
                    }
                }
                Switch {
                    id: booleanSwitch
                    checked: modelData.value
                    onCheckedChanged: objectConfigPage.updateValue(modelData.index, modelData.key, booleanSwitch.checked)
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                HelpButton {
                    configCategory: objectConfigPage.configCategory
                }
            }
            required property var modelData
        }
    }
    DelegateChoice {
        roleValue: "function"
        ItemDelegate {
            width: chooser.width
            onClicked: modelData.value()
            contentItem: ColumnLayout {
                Label {
                    Layout.fillWidth: true
                    text: modelData.label
                    elide: Text.ElideMiddle
                    font.weight: Font.Medium
                    wrapMode: Text.WordWrap
                }
                Label {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    elide: Text.ElideMiddle
                    font.weight: Font.Light
                    wrapMode: Text.WordWrap
                    Component.onCompleted: text = modelData.statusText ?? ""
                }
            }
            required property var modelData
        }
    }
    DelegateChoice {
        roleValue: "filepath"
        ItemDelegate {
            width: chooser.width
            contentItem: RowLayout {
                ColumnLayout {
                    Layout.fillWidth: true
                    enabled: modelData.enabled ?? true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        Layout.fillWidth: true
                        text: modelData.value
                        elide: Text.ElideMiddle
                        font.weight: Font.Light
                        wrapMode: Text.WordWrap
                    }
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                IconOnlyButton {
                    text: qsTr("Clear")
                    enabled: modelData.enabled ?? true
                    icon.source: QuickUI.faUrlBase + "undo"
                    onClicked: objectConfigPage.updateValue(modelData.index, modelData.key, "")
                }
                IconOnlyButton {
                    id: manualFileDlgButton
                    text: qsTr("Edit manually")
                    enabled: modelData.enabled ?? true
                    icon.source: QuickUI.faUrlBase + "pencil"
                    onClicked: manualFileDlg.open()
                }
                HelpButton {
                    id: fileHelpButton
                    configCategory: objectConfigPage.configCategory
                }
            }
            onClicked: (modelData.enabled ?? true) && fileDlg.open()
            FileDialog {
                id: fileDlg
                title: modelData.label
                fileMode: modelData.fileMode ?? FileDialog.OpenFile
                onAccepted: objectConfigPage.updateValue(modelData.index, modelData.key, SyncthingModels.resolveUrl(fileDlg.selectedFile))
            }
            EditTextFieldDialog {
                id: manualFileDlg
                helpButton: fileHelpButton
            }
            required property var modelData
            property alias manualButton: manualFileDlgButton
            property alias dialog: manualFileDlg
        }
    }
    DelegateChoice {
        roleValue: "folderpath"
        ItemDelegate {
            width: chooser.width
            contentItem: RowLayout {
                ColumnLayout {
                    Layout.fillWidth: true
                    enabled: modelData.enabled ?? true
                    Label {
                        Layout.fillWidth: true
                        text: modelData.label
                        elide: Text.ElideMiddle
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        id: folderpathValue
                        Layout.fillWidth: true
                        text: modelData.value
                        elide: Text.ElideMiddle
                        font.weight: Font.Light
                        wrapMode: Text.WordWrap
                    }
                }
                ArrayElementButtons {
                    page: objectConfigPage
                    rowData: modelData
                }
                IconOnlyButton {
                    text: qsTr("Clear")
                    enabled: modelData.enabled ?? true
                    icon.source: QuickUI.faUrlBase + "undo"
                    onClicked: objectConfigPage.updateValue(modelData.index, modelData.key, "")
                }
                IconOnlyButton {
                    id: manualFolderDlgButton
                    text: qsTr("Edit manually")
                    enabled: modelData.enabled ?? true
                    icon.source: QuickUI.faUrlBase + "pencil"
                    onClicked: manualFolderDlg.open()
                }
                HelpButton {
                    id: folderHelpButton
                    configCategory: objectConfigPage.configCategory
                }
            }
            onClicked: (modelData.enabled ?? true) && folderDlg.open()
            FolderDialog {
                id: folderDlg
                title: modelData.label
                currentFolder: encodeURIComponent(folderpathValue.text)
                onAccepted: objectConfigPage.updateValue(modelData.index, modelData.key, SyncthingModels.resolveUrl(folderDlg.selectedFolder))
            }
            EditTextFieldDialog {
                id: manualFolderDlg
                helpButton: folderHelpButton
            }
            required property var modelData
            property alias manualButton: manualFolderDlgButton
            property alias dialog: manualFolderDlg
        }
    }
    required property var objectConfigPage
    property real width: objectListView.width - (objectListView.ScrollBar?.vertical ? objectListView.ScrollBar.vertical.width : 0)
    function displayText(data, inputMethodHints = Qt.ImhNone) {
        return (inputMethodHints & Qt.ImhHiddenText) ? (data?.toString() ? "•••" : "") : (data?.toString() ?? "");
    }
}
