import QtQuick
import QtQuick.Layouts
import SimpleNote
import SimpleNote.Core

AppDialog {
    id: dialog
    signal changeFolder()
    title: qsTr("Settings")
    width: 640
    // scale the running window was started with, a new one applies after a restart
    property real appliedScale: 1
    Component.onCompleted: appliedScale = AppSettings.uiScale

    component SectionTitle: Text {
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: 11
        font.weight: Font.DemiBold
        font.letterSpacing: 1.1
    }

    component ShortcutRow: RowLayout {
        property string keys
        property string action
        spacing: 10
        Layout.fillWidth: true
        Layout.preferredWidth: 1 // both grid columns get the same width
        Text {
            Layout.preferredWidth: 128
            text: parent.keys
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
        }
        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: parent.action
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: dialog.title
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
            IconButton {
                iconName: "close"
                onClicked: dialog.close()
            }
        }

        SectionTitle {
            Layout.topMargin: 18
            text: qsTr("NOTES FOLDER")
        }
        Rectangle {
            Layout.topMargin: 8
            Layout.fillWidth: true
            implicitHeight: folderRow.implicitHeight + 20
            radius: Theme.radius
            color: Theme.surface
            RowLayout {
                id: folderRow
                anchors.fill: parent
                anchors.margins: 10
                anchors.leftMargin: 12
                spacing: 8
                Icon {
                    name: "folder"
                    size: 15
                }
                Text {
                    Layout.fillWidth: true
                    text: App.notesDirectoryDisplay
                    elide: Text.ElideMiddle
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSize
                }
                AppButton {
                    text: qsTr("Open")
                    implicitHeight: 28
                    onClicked: App.showInFileManager("")
                }
                AppButton {
                    text: qsTr("Change…")
                    implicitHeight: 28
                    onClicked: dialog.changeFolder()
                }
            }
        }
        Text {
            Layout.topMargin: 8
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: qsTr("Notes are stored as plain .md files. Other files in the folder are never modified or deleted.")
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
        }

        SectionTitle {
            Layout.topMargin: 22
            text: qsTr("INTERFACE SIZE")
        }
        RowLayout {
            Layout.topMargin: 8
            Layout.fillWidth: true
            spacing: 6
            Repeater {
                model: [0.9, 1.0, 1.1, 1.25, 1.5, 1.75]
                AppButton {
                    required property real modelData
                    objectName: "uiScale_" + Math.round(modelData * 100)
                    implicitWidth: 64
                    implicitHeight: 28
                    text: Math.round(modelData * 100) + " %"
                    kind: Math.abs(AppSettings.uiScale - modelData) < 0.001 ? "primary" : "secondary"
                    onClicked: AppSettings.uiScale = modelData
                }
            }
            Item { Layout.fillWidth: true }
        }
        RowLayout {
            Layout.topMargin: 8
            Layout.fillWidth: true
            visible: Math.abs(AppSettings.uiScale - dialog.appliedScale) > 0.001
            spacing: 8
            Text {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("The new size is used after a restart.")
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
            }
            AppButton {
                objectName: "restartButton"
                text: qsTr("Restart now")
                kind: "primary"
                implicitHeight: 28
                onClicked: {
                    dialog.close()
                    App.requestRestart()
                    Window.window.close()
                }
            }
        }

        SectionTitle {
            Layout.topMargin: 22
            text: qsTr("KEYBOARD SHORTCUTS")
        }
        GridLayout {
            Layout.topMargin: 8
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 18
            rowSpacing: 5
            ShortcutRow { keys: "Ctrl+N"; action: qsTr("New note") }
            ShortcutRow { keys: "Ctrl+B / I / U"; action: qsTr("Text styles") }
            ShortcutRow { keys: "Ctrl+Shift+N"; action: qsTr("New folder") }
            ShortcutRow { keys: "Ctrl+Shift+X"; action: qsTr("Strikethrough") }
            ShortcutRow { keys: "Ctrl+F"; action: qsTr("Search notes") }
            ShortcutRow { keys: "Ctrl+E"; action: qsTr("Inline code") }
            ShortcutRow { keys: "F2"; action: qsTr("Rename note") }
            ShortcutRow { keys: "Ctrl+1 … 6, Ctrl+0"; action: qsTr("Heading / text") }
            ShortcutRow { keys: "Ctrl+\\"; action: qsTr("Toggle sidebar") }
            ShortcutRow { keys: "Ctrl+Shift+7 / 8 / 9"; action: qsTr("Lists") }
            ShortcutRow { keys: "Ctrl+S"; action: qsTr("Save now") }
            ShortcutRow { keys: "Ctrl+K"; action: qsTr("Link") }
            ShortcutRow { keys: "Tab / Shift+Tab"; action: qsTr("Indent list") }
            ShortcutRow { keys: "Ctrl+Shift+Q / C"; action: qsTr("Quote / code block") }
            ShortcutRow { keys: "Ctrl+Alt+N"; action: qsTr("New text file") }
            ShortcutRow { keys: "Ctrl+,"; action: qsTr("Settings") }
            ShortcutRow { keys: "Ctrl+Click"; action: qsTr("Open link") }
            ShortcutRow { keys: "Ctrl+O"; action: qsTr("Open file") }
            ShortcutRow { keys: "Ctrl+Shift+P"; action: qsTr("Pin / unpin note") }
            ShortcutRow { keys: "Double click"; action: qsTr("New note (empty area)") }
        }

        Rectangle {
            Layout.topMargin: 20
            Layout.fillWidth: true
            implicitHeight: 1
            color: Theme.border
        }
        Text {
            Layout.topMargin: 12
            text: qsTr("Simple Note %1").arg(App.version)
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
        }
    }
}
