import QtQuick

import Main

AdvancedConfigPage {
    title: qsTr("Advanced config of device \"%1\"").arg(devName)
    entryName: qsTr("device")
    entriesKey: "devices"
    isEntry: (device) => device.deviceID === devId
    configCategory: "config-option-device"
    componentName: "AdvancedDevConfigPage.qml"
    specialEntries: [ // have most important fields on top
        {key: "deviceID", label: "Device ID"},
        {key: "name", label: "Device Name"},
        {key: "group", label: "Group"},
        {key: "paused", label: "Paused"},
    ]
    required property string devName
    required property string devId
    canRemove: !isThisDevice
    readonly property bool isThisDevice: devId.length > 0 && devId === SyncthingData.connection?.myId
    function makeNewConfig() {
        const config = SyncthingData.connection.rawConfig?.defaults?.device;
        if (typeof config !== "object" || config.deviceID === undefined) {
            return undefined;
        }

        // add device ID and name as default values for deviceID/name
        if (devId.length > 0) {
            config.deviceID = devId;
        }
        if (devName.length > 0) {
            config.name = devName;
        }

        isNew = true;
        return config;
    }
    function updateIdentification() {
        const id = configObject.deviceID ?? "";
        const name = configObject.name ?? "";
        devName = name.length > 0 ? name : id;
        if (!configObjectExists) {
            devId = id;
        }
    }
}
