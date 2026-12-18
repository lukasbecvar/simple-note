import QtQuick
import QtQuick.Layouts
import SimpleNote
import SimpleNote.Core

Rectangle {
    id: bar
    required property var window
    property bool sidebarVisible: true
    readonly property bool maximized: window.visibility === 4 /* Window.Maximized */ || window.visibility === 5
    signal toggleSidebar()
    signal openSettings()
    implicitHeight: Theme.titleBarHeight
    color: Theme.sidebar

    function toggleMaximized() {
        if (maximized)
            window.showNormal()
        else
            window.showMaximized()
    }

    Item {
        anchors.fill: parent
        DragHandler {
            target: null
            onActiveChanged: if (active) bar.window.startSystemMove()
        }
        TapHandler {
            acceptedButtons: Qt.LeftButton
            onDoubleTapped: bar.toggleMaximized()
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        spacing: 6

        Rectangle {
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            radius: 4
            color: Theme.accent
            Icon {
                anchors.centerIn: parent
                name: "note"
                size: 12
                strokeWidth: 1.4
                color: "#1b1b1b"
            }
        }

        Text {
            text: "Simple Note"
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
            font.weight: Font.Medium
            Layout.rightMargin: 6
        }

        IconButton {
            visible: App.hasNotesDirectory
            iconName: "sidebar"
            tooltip: (bar.sidebarVisible ? qsTr("Hide sidebar") : qsTr("Show sidebar")) + "  (Ctrl+\\)"
            active: bar.sidebarVisible
            implicitWidth: 26
            implicitHeight: 26
            iconSize: 15
            onClicked: bar.toggleSidebar()
        }

        Item { Layout.fillWidth: true }

        IconButton {
            visible: App.hasNotesDirectory
            iconName: "settings"
            tooltip: qsTr("Settings") + "  (Ctrl+,)"
            implicitWidth: 26
            implicitHeight: 26
            iconSize: 15
            Layout.rightMargin: 6
            onClicked: bar.openSettings()
        }

        Row {
            Layout.alignment: Qt.AlignTop
            WindowButton {
                iconName: "minimize"
                onClicked: bar.window.showMinimized()
            }
            WindowButton {
                iconName: bar.maximized ? "restore" : "maximize"
                onClicked: bar.toggleMaximized()
            }
            WindowButton {
                iconName: "close"
                isClose: true
                onClicked: bar.window.close()
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Theme.border
    }
}
