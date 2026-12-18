import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import SimpleNote
import SimpleNote.Core

Rectangle {
    id: welcome
    readonly property int cardWidth: Math.min(340, width - 64)
    signal chooseFolder()
    color: Theme.background

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(440, parent.width - 64)
        spacing: 0

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 56
            Layout.preferredHeight: 56
            radius: 14
            color: Theme.accent
            Icon {
                anchors.centerIn: parent
                name: "note"
                size: 32
                strokeWidth: 1.5
                color: "#1b1b1b"
            }
        }

        Text {
            Layout.topMargin: 24
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Welcome to Simple Note")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: 24
            font.weight: Font.DemiBold
        }

        Text {
            Layout.topMargin: 10
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            lineHeight: 1.35
            text: qsTr("Choose a folder for your notes. Every note is a plain Markdown file in that folder — no account, no cloud, no database. You can open the files with any other editor.")
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: 14
        }

        AppButton {
            Layout.topMargin: 28
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: welcome.cardWidth
            implicitHeight: 36
            kind: "primary"
            text: qsTr("Choose a folder…")
            onClicked: welcome.chooseFolder()
        }

        AbstractButton {
            id: defaultFolder
            objectName: "useDefaultFolder"
            Layout.topMargin: 10
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: welcome.cardWidth
            implicitHeight: defaultColumn.implicitHeight + 20
            hoverEnabled: true
            focusPolicy: Qt.TabFocus
            onClicked: App.chooseNotesDirectory(App.defaultNotesDirectory)
            background: Rectangle {
                radius: Theme.radius
                color: defaultFolder.down ? Theme.pressed : defaultFolder.hovered ? "#2f2f2f" : Theme.surface
                border.color: defaultFolder.hovered || defaultFolder.visualFocus ? "#454545" : Theme.border
                Behavior on color { ColorAnimation { duration: Theme.fast } }
            }

            contentItem: RowLayout {
                spacing: 12
                Icon {
                    Layout.leftMargin: 14
                    name: "folder"
                    size: 18
                    color: defaultFolder.hovered ? Theme.accent : Theme.textSecondary
                }
                ColumnLayout {
                    id: defaultColumn
                    Layout.fillWidth: true
                    Layout.rightMargin: 14
                    spacing: 2
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Use the default folder")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSize
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                    }
                    Text {
                        id: defaultPath
                        Layout.fillWidth: true
                        text: App.defaultNotesDirectory
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideMiddle
                    }
                }
            }

            AppToolTip {
                visible: defaultFolder.hovered && defaultPath.truncated
                text: App.defaultNotesDirectory
            }
        }

        Text {
            Layout.topMargin: 18
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("You can change the folder later in Settings.")
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
        }
    }
}
