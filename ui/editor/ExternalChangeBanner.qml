import QtQuick
import QtQuick.Layouts
import SimpleNote
import SimpleNote.Core

Rectangle {
    id: banner
    visible: App.externalState !== App.NoExternalChange
    implicitHeight: visible ? layout.implicitHeight + 20 : 0
    radius: Theme.radius
    color: "#2a2419"
    border.color: "#5a4a2e"

    RowLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: 10
        anchors.leftMargin: 14
        spacing: 10

        Icon {
            name: "warning"
            size: 16
            color: Theme.accent
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: App.externalState === App.ExternalDeleted
                  ? qsTr("This note was deleted or moved by another program.")
                  : qsTr("This note was changed by another program while you were editing it.")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize
        }
        AppButton {
            text: App.externalState === App.ExternalDeleted ? qsTr("Close note") : qsTr("Load their version")
            onClicked: App.loadTheirs()
        }
        AppButton {
            kind: "primary"
            text: App.externalState === App.ExternalDeleted ? qsTr("Save it again") : qsTr("Keep my version")
            onClicked: App.keepMine()
        }
    }
}
