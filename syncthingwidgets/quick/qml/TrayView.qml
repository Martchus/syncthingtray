import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material

import Main
import Tray

Pane {
    id: mainPane
    padding: 0
    anchors.fill: parent
    font.pointSize: QuickUI.font.pointSize
    Material.theme: theming.Material.theme
    Material.primary: theming.Material.primary
    Material.accent: theming.Material.accent
    background: Rectangle {
        color: theming.baseColor(mainPane.palette)
    }
    ColumnLayout {
        anchors.fill: parent
        Pane {
            padding: 4
            topPadding: 4
            bottomPadding: 6
            Layout.fillWidth: true
            TapHandler {
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
                acceptedButtons: Qt.LeftButton
                onPressedChanged: pressed && TrayWidget.startSystemMove()
            }
            ColumnLayout {
                anchors.fill: parent
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    Button {
                        id: connectButton
                        display: AbstractButton.TextBesideIcon
                        state: SyncthingData.connectButtonState
                        flat: true
                        implicitWidth: implicitContentWidth + leftPadding + rightPadding
                        leftPadding: 4
                        rightPadding: 4
                        states: [
                            State {
                                name: "disconnected"
                                PropertyChanges {
                                    target: connectButton
                                    text: qsTr("Connect to Syncthing")
                                    icon.source: QuickUI.faUrlBase + "refresh"
                                    icon.name: "view-refresh-symbolic"
                                    enabled: true
                                }
                            },
                            State {
                                name: "connecting"
                                PropertyChanges {
                                    target: connectButton
                                    text: qsTr("Connecting …")
                                    icon.source: QuickUI.faUrlBase + "spinner"
                                    icon.name: "process-working-symbolic"
                                    enabled: false
                                }
                            },
                            State {
                                name: "paused"
                                PropertyChanges {
                                    target: connectButton
                                    text: qsTr("Resume")
                                    icon.source: QuickUI.faUrlBase + "play"
                                    icon.name: "media-playback-start-symbolic"
                                    enabled: true
                                }
                            },
                            State {
                                name: "idle"
                                PropertyChanges {
                                    target: connectButton
                                    text: qsTr("Pause")
                                    icon.source: QuickUI.faUrlBase + "pause"
                                    icon.name: "media-playback-pause-symbolic"
                                    enabled: true
                                }
                            }
                        ]
                        onClicked: SyncthingData.connection.changeStatus()
                    }
                    Button {
                        id: startStopButton
                        display: AbstractButton.TextBesideIcon
                        flat: true
                        implicitWidth: implicitContentWidth + leftPadding + rightPadding
                        leftPadding: 4
                        rightPadding: 4
                        state: {
                            if (!SyncthingData.connection.local || !TrayWidget.startStopEnabled) {
                                return "remote-only"
                            }
                            const target = TrayWidget.startStopButtonTarget
                            if (!target || target.serviceManagerAvailable === false) {
                                return "remote-only"
                            }
                            return target.running || target.starting ? "running" : "stopped"
                        }
                        states: [
                            State {
                                name: "running"
                                PropertyChanges {
                                    target: startStopButton
                                    text: qsTr("Stop")
                                    icon.source: QuickUI.faUrlBase + "stop"
                                    icon.name: "media-playback-stop-symbolic"
                                }
                            },
                            State {
                                name: "stopped"
                                PropertyChanges {
                                    target: startStopButton
                                    text: qsTr("Start")
                                    icon.source: QuickUI.faUrlBase + "play"
                                    icon.name: "media-playback-start-symbolic"
                                }
                            },
                            State {
                                name: "remote-only"
                                PropertyChanges {
                                    target: startStopButton
                                    text: qsTr("Shutdown")
                                    icon.source: QuickUI.faUrlBase + "power-off"
                                    icon.name: "system-shutdown-symbolic"
                                }
                            }
                        ]
                        visible: TrayWidget.startStopEnabled || (SyncthingData.connection.connected && !SyncthingData.connection.local)
                        onClicked: state === "remote-only" ? SyncthingData.connection.shutdown() : TrayWidget.toggleRunning()
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    IconOnlyButton {
                        id: notificationsButton
                        Layout.fillHeight: true
                        Layout.preferredWidth: height
                        icon.width: width - 16
                        icon.height: height - 16
                        scale: 1.0
                        visible: SyncthingData.connection.hasErrors
                        text: qsTr("Show notifications/errors")
                        icon.source: QuickUI.faUrlBase + "exclamation-triangle"
                        icon.name: Utils.fallbackIconName("dialog-warning-symbolic")
                        onClicked: TrayWidget.showNotifications()
                        onPressAndHold: notificationsMenu.showCenteredIn(notificationsButton)
                        TapHandler {
                            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
                            acceptedButtons: Qt.RightButton
                            onTapped: notificationsMenu.showCenteredIn(notificationsButton)
                        }
                        CustomMenu {
                            id: notificationsMenu
                            MenuItem {
                                text: qsTr("Show notifications")
                                onTriggered: TrayWidget.showNotifications()
                            }
                            MenuItem {
                                text: qsTr("Dismiss notifications")
                                onTriggered: SyncthingData.connection.requestClearingErrors()
                            }
                        }
                    }
                    IconOnlyButton {
                        Layout.fillHeight: true
                        Layout.preferredWidth: height
                        icon.width: width - 16
                        icon.height: height - 16
                        scale: 1.0
                        text: qsTr("Open Syncthing")
                        icon.source: QuickUI.faUrlBase + "syncthing"
                        icon.name: Utils.fallbackIconName("applications-internet-symbolic")
                        onClicked: TrayWidget.showSyncthingUI()
                    }
                    IconOnlyButton {
                        Layout.fillHeight: true
                        Layout.preferredWidth: height
                        icon.width: width - 16
                        icon.height: height - 16
                        scale: 1.0
                        text: qsTr("Settings")
                        icon.source: QuickUI.faUrlBase + "cog"
                        icon.name: Utils.fallbackIconName("preferences-system-symbolic")
                        onClicked: TrayWidget.showSettingsDialog()
                    }
                    IconOnlyButton {
                        Layout.fillHeight: true
                        Layout.preferredWidth: height
                        icon.width: width - 16
                        icon.height: height - 16
                        scale: 1.0
                        text: qsTr("About")
                        icon.source: QuickUI.faUrlBase + "info-circle"
                        icon.name: Utils.fallbackIconName("help-about-symbolic")
                        onClicked: TrayWidget.showAboutDialog()
                    }
                    Button {
                        id: connectionsButton
                        flat: true
                        implicitWidth: implicitContentWidth + leftPadding + rightPadding
                        leftPadding: 4
                        rightPadding: 4
                        display: AbstractButton.TextBesideIcon
                        visible: TrayWidget.hasMultipleConnections
                        text: TrayWidget.currentConnectionConfigName
                        icon.source: QuickUI.faUrlBase + "plug"
                        icon.name: "network-connect-symbolic"
                        onClicked: TrayWidget.showConnectionsMenu(connectionsButton)
                    }
                }
                GridLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: parent.width
                    columns: 3
                    StatisticsRow {
                        stats: SyncthingData.connection.overallDirStatistics.global
                        labelText: qsTr("Global state")
                        iconName: "globe"
                    }
                    ForkAwesomeIcon {
                        Layout.leftMargin: 5
                        iconName: "cloud-download"
                        opacity: 0.5
                    }
                    Label {
                        Layout.fillWidth: true
                        text: SyncthingModels.formatTraffic(SyncthingData.connection.totalIncomingTraffic, SyncthingData.connection.totalIncomingRate)
                        elide: Text.ElideMiddle
                        wrapMode: Text.Wrap
                        font.weight: Font.Light
                    }
                    StatisticsRow {
                        stats: SyncthingData.connection.overallDirStatistics.local
                        labelText: qsTr("Local state")
                        iconName: "home"
                    }
                    ForkAwesomeIcon {
                        Layout.leftMargin: 5
                        iconName: "cloud-upload"
                        opacity: 0.5
                    }
                    Label {
                        Layout.fillWidth: true
                        text: SyncthingModels.formatTraffic(SyncthingData.connection.totalOutgoingTraffic, SyncthingData.connection.totalOutgoingRate)
                        elide: Text.ElideMiddle
                        wrapMode: Text.Wrap
                        font.weight: Font.Light
                    }
                }
            }
        }
        Keys.onLeftPressed: (event) => {
            tabBar.setCurrentIndex(tabBar.currentIndex > 0 ? tabBar.currentIndex - 1 : tabBar.count - 1);
            pageStack.setCurrentIndex(tabBar.currentItem.tabIndex);
        }
        Keys.onRightPressed: (event) => {
            tabBar.setCurrentIndex(tabBar.currentIndex < tabBar.count - 1 ? tabBar.currentIndex + 1 : 0);
            pageStack.setCurrentIndex(tabBar.currentItem.tabIndex);
        }
        Keys.onPressed: (event) => {
            if ((event.modifiers === Qt.NoModifier) && ((event.key >= Qt.Key_0 && event.key <= Qt.Key_9) || (event.key >= Qt.Key_A && event.key <= Qt.Key_Z)) && searchField.enabled) {
                searchField.visible = true;
                searchField.text += event.text;
                searchField.forceActiveFocus();
            }
        }
        StackLayout {
            id: pageStack
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            onCurrentIndexChanged: {
                TrayWidget.handleCurrentTabChanged(pageStack.currentIndex);
                searchField.init(pageStack.currentIndex);
            }
            DirListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                anchors.fill: null
                focus: StackLayout.isCurrentItem
                stackView: null
            }
            DevListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                anchors.fill: null
                focus: StackLayout.isCurrentItem
                stackView: null
            }
            ChangesListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                focus: StackLayout.isCurrentItem
                anchors.fill: null
            }
            readonly property Item currentItem: pageStack.itemAt(pageStack.currentIndex)
            function setCurrentIndex(index) {
                pageStack.currentIndex = Math.min(Math.max(0, index), pageStack.count - 1);
            }
        }
        Pane {
            padding: 0
            Layout.fillWidth: true
            contentWidth: tabBar.implicitWidth
            contentHeight: tabBar.implicitHeight
            TabBar {
                id: tabBar
                anchors.fill: parent
                topPadding: 2
                bottomPadding: 2
                rightPadding: toolBar.width
                position: TabBar.Footer
                MainTabButton {
                    id: foldersButton
                    text: qsTr("Folders")
                    iconName: "folder"
                    iconNameTheme: "folder-symbolic"
                    tabIndex: 0
                    displayWithIcon: AbstractButton.TextBesideIcon
                }
                MainTabButton {
                    id: devsButton
                    text: qsTr("Devices")
                    iconName: "sitemap"
                    iconNameTheme: "preferences-system-network-symbolic"
                    tabIndex: 1
                    displayWithIcon: AbstractButton.TextBesideIcon
                }
                MainTabButton {
                    text: qsTr("Recent changes")
                    iconName: "history"
                    iconNameTheme: "view-history"
                    tabIndex: 2
                    displayWithIcon: AbstractButton.TextBesideIcon
                }
            }
            RowLayout{
                id: toolBar
                anchors.right: tabBar.right
                anchors.verticalCenter: tabBar.verticalCenter
                IconOnlyButton {
                    visible: tabBar.currentIndex === foldersButton.tabIndex
                    text: qsTr("Add folder")
                    icon.source: QuickUI.faUrlBase + "plus"
                    icon.name: Utils.fallbackIconName("list-add-symbolic")
                    onClicked: QuickUI.editDir("", "", null)
                }
                IconOnlyButton {
                    visible: tabBar.currentIndex === devsButton.tabIndex
                    text: qsTr("Add device")
                    icon.source: QuickUI.faUrlBase + "plus"
                    icon.name: Utils.fallbackIconName("list-add-symbolic")
                    onClicked: QuickUI.editDev("", "", null)
                }
                IconOnlyButton {
                    text: qsTr("Rescan all")
                    icon.source: QuickUI.faUrlBase + "refresh"
                    icon.name: Utils.fallbackIconName("view-refresh-symbolic")
                    onClicked: SyncthingData.connection.rescanAllDirs()
                }
                IconOnlyButton {
                    text: qsTr("Show ID")
                    icon.source: QuickUI.faUrlBase + "qrcode"
                    icon.name: Utils.fallbackIconName("view-barcode-qr-symbolic")
                    onClicked: TrayWidget.showOwnDeviceId()
                }
                IconOnlyButton {
                    text: qsTr("Show logs")
                    icon.source: QuickUI.faUrlBase + "terminal"
                    icon.name: Utils.fallbackIconName("terminal-app-symbolic")
                    onClicked: TrayWidget.showLog()
                }
                IconOnlyButton {
                    text: qsTr("Filter")
                    icon.source: QuickUI.faUrlBase + "search"
                    icon.name: Utils.fallbackIconName("system-search-symbolic")
                    onClicked: searchField.toggle()
                }
            }
            SearchField {
                id: searchField
                visible: false
                focus: visible
                anchors.bottom: toolBar.top
                anchors.right: toolBar.right
                width: 250
                live: true
                enabled: pageStack.currentItem.mainModel !== undefined
                onSearchTriggered: searchField.apply(searchField.text)
                onClearButtonPressed: searchField.apply("", true)
                Keys.onEscapePressed: searchField.apply(searchField.text = "", true)
                Component.onCompleted: searchField.init();
                function toggle() {
                    return ((searchField.visible = !searchField.visible)) && searchField.forceActiveFocus();
                }
                function init(index) {
                    searchField.text = pageStack.itemAt(index ?? pageStack.currentIndex).mainModel?.filterRegularExpressionPattern() ?? "";
                }
                function apply(text, hide) {
                    pageStack.currentItem.mainModel?.setFilterRegularExpressionPattern(text);
                    if (hide) {
                        searchField.visible = false;
                    }
                }
            }
        }
    }
    readonly property Theming theming: Theming {
        currentPage: null
    }
}
