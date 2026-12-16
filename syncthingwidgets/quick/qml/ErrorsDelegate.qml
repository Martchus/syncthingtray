import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material

import Main

ItemDelegate {
    width: listView.width
    onPressAndHold: SyncthingModels.copyText(`${modelData.when}\n${modelData.url ? modelData.url + ': ' : ''}${modelData.message}`)
    contentItem: GridLayout {
        columns: 2
        columnSpacing: 10
        ForkAwesomeIcon {
            iconName: "calendar"
        }
        Label {
            Layout.fillWidth: true
            text: modelData.when
            elide: Text.ElideMiddle
            font.weight: Font.Light
        }
        ForkAwesomeIcon {
            iconName: "exclamation-triangle"
        }
        Label {
            Layout.fillWidth: true
            text: modelData.message
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.weight: Font.Light
        }
    }
    required property var modelData
}
