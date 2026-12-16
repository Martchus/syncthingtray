import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material

import Main

ListView {
    id: detailsView
    Layout.fillWidth: true
    Layout.preferredHeight: height
    visible: false
    interactive: false

    required property ItemDelegate mainDelegate
    property ListView mainView: mainDelegate.mainView

    onCountChanged: {
        const d = detailsView.delegate.createObject(detailsView, {detailName: "", detailValue: ""});
        detailsView.height = detailsView.count * d.height;
        d.destroy();
    }

    model: DelegateModel {
        model: mainView.mainModel
        rootIndex: mainView.mainModel?.index(modelData.index, 0)
        delegate: Item {
            id: detailItem
            width: detailsView.width
            height: detailRow.implicitHeight

            property string detailName: name ?? ""
            property string detailValue: detail ?? ""

            RowLayout {
                id: detailRow
                width: parent.width
                spacing: 10 * QuickUI.densityScale
                Item {
                    Layout.preferredWidth: Math.max(16, mainDelegate.statusIconWidth)
                    Layout.preferredHeight: 18
                    Icon {
                        anchors.centerIn: parent
                        source: detailIcon
                        width: 16
                        height: 16
                    }
                }
                Label {
                    text: detailName
                    font.weight: Font.Light
                }
                Label {
                    id: detailLabel
                    Layout.fillWidth: true
                    text: detailValue
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    font.weight: Font.Light
                    horizontalAlignment: Qt.AlignRight
                    ToolTip.delay: 1000
                    MouseArea {
                        id: mouseArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onPressAndHold: SyncthingModels.copyText(detailValue)
                        onContainsMouseChanged: {
                            const toolTip = detailLabel.ToolTip;
                            const text = detailTooltip ?? "";
                            text.length > 0 && mouseArea.containsMouse ? toolTip.show(text, 5000) : toolTip.hide()
                        }
                    }
                }
            }
        }
    }
}
