import QtQuick
import QtQuick.Layouts
import SimpleNote
import SimpleNote.Core

Rectangle {
    id: bar
    implicitHeight: Theme.statusBarHeight
    color: Theme.sidebar

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        color: Theme.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 14
        spacing: 14

        Item {
            Layout.fillHeight: true
            Layout.fillWidth: true
            Layout.minimumWidth: 60
            Row {
                id: folderRow
                anchors.verticalCenter: parent.verticalCenter
                x: 4
                spacing: 6
                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "folder"
                    size: 13
                    color: folderMouse.containsMouse ? Theme.textSecondary : Theme.textMuted
                }
                Text {
                    id: folderText
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, Math.max(0, folderRow.parent.width - 27))
                    elide: Text.ElideMiddle
                    text: App.notesDirectoryDisplay
                    color: folderMouse.containsMouse ? Theme.text : Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                }
            }
            MouseArea {
                id: folderMouse
                width: folderRow.width + 8
                height: parent.height
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: App.showInFileManager("")
            }
            AppToolTip {
                visible: folderMouse.containsMouse
                text: folderText.truncated ? App.notesDirectoryDisplay : qsTr("Open the notes folder")
            }
        }

        Text {
            visible: App.hasCurrentNote
            text: Editor.wordCount === 1 ? qsTr("1 word") : qsTr("%1 words").arg(Editor.wordCount)
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
        }

        Row {
            visible: App.hasCurrentNote
            spacing: 6
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 6
                height: 6
                radius: 3
                color: App.saveState === App.SaveFailed ? Theme.danger : App.saveState === App.Saved ? "#6f8f5f" : Theme.accent
                Behavior on color { ColorAnimation { duration: Theme.normal } }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: {
                    switch (App.saveState) {
                    case App.Saved: return qsTr("All changes saved")
                    case App.Saving: return qsTr("Saving…")
                    case App.Unsaved: return qsTr("Editing")
                    default: return qsTr("Could not save")
                    }
                }
                color: App.saveState === App.SaveFailed ? Theme.danger : Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }
}
