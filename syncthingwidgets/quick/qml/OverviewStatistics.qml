import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material

import Main

ColumnLayout {
    id: statisticsLayout
    property int sideMargin: 15
    property alias localSyncProgress: localSyncProgress
    LocalSyncProgress {
        id: localSyncProgress
        Layout.fillWidth: true
        Layout.leftMargin: statisticsLayout.sideMargin
        Layout.rightMargin: statisticsLayout.sideMargin
        spacing: 10
    }
    RemoteSyncProgress {
        Layout.fillWidth: true
        Layout.leftMargin: statisticsLayout.sideMargin
        Layout.rightMargin: statisticsLayout.sideMargin
        spacing: 10
    }
    StatisticsRow {
        Layout.fillWidth: true
        Layout.leftMargin: statisticsLayout.sideMargin
        Layout.rightMargin: statisticsLayout.sideMargin
        stats: localSyncProgress.stats.global
        labelText: qsTr("Global state")
        iconName: "globe"
    }
    StatisticsRow {
        Layout.fillWidth: true
        Layout.leftMargin: statisticsLayout.sideMargin
        Layout.rightMargin: statisticsLayout.sideMargin
        stats: localSyncProgress.stats.local
        labelText: qsTr("Local state")
        iconName: "home"
    }
    TrafficRow {
        Layout.fillWidth: true
        Layout.leftMargin: statisticsLayout.sideMargin
        Layout.rightMargin: statisticsLayout.sideMargin
    }
}
