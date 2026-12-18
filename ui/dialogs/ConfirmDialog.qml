import QtQuick
import QtQuick.Layouts
import SimpleNote

AppDialog {
    id: dialog
    property string message
    property string confirmText: qsTr("Delete")
    property bool danger: true
    signal confirmed()
    width: 400

    contentItem: ColumnLayout {
        spacing: 0
        Text {
            text: dialog.title
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }
        Text {
            Layout.topMargin: 10
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            lineHeight: 1.3
            text: dialog.message
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize
        }
        RowLayout {
            Layout.topMargin: 22
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            AppButton {
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }
            AppButton {
                id: confirm
                kind: dialog.danger ? "danger" : "primary"
                text: dialog.confirmText
                onClicked: {
                    dialog.close()
                    dialog.confirmed()
                }
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }
        }
    }

    onOpened: confirm.forceActiveFocus()
}
