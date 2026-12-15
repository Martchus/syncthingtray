import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material

import Main

RowLayout {
    id: trafficRow
    spacing: 15
    ForkAwesomeIcon {
        iconName: "tachometer"
        Layout.alignment: Qt.AlignHCenter | Qt.AlignTop
    }
    GridLayout {
        columns: trafficRow.width > 300 ? 4 : 2
        ForkAwesomeIcon {
            iconName: "cloud-download"
            opacity: 0.5
        }
        Label {
            text: SyncthingModels.formatTraffic(SyncthingData.connection.totalIncomingTraffic, SyncthingData.connection.totalIncomingRate)
            elide: Text.ElideMiddle
            wrapMode: Text.Wrap
            font.weight: Font.Light
        }
        ForkAwesomeIcon {
            iconName: "cloud-upload"
            opacity: 0.5
        }
        Label {
            text: SyncthingModels.formatTraffic(SyncthingData.connection.totalOutgoingTraffic, SyncthingData.connection.totalOutgoingRate)
            elide: Text.ElideMiddle
            wrapMode: Text.Wrap
            font.weight: Font.Light
        }
    }
}
