import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import SimpleNote
import SimpleNote.Core

Popup {
    id: popup
    signal finished()

    function openFor(item) {
        const pos = item.mapToItem(parent, 0, item.height + 6)
        x = Math.max(8, Math.min(pos.x - 8, parent.width - width - 8))
        y = pos.y
        url.text = Editor.link
        open()
    }

    popupType: Popup.Item
    width: 340
    padding: 10
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    onOpened: {
        url.forceActiveFocus()
        url.selectAll()
    }
    onClosed: finished()

    background: Rectangle {
        color: Theme.surface
        border.color: Theme.border
        radius: Theme.radius
        PopupShadow { radius: Theme.radius }
    }

    contentItem: ColumnLayout {
        spacing: 8
        AppTextField {
            id: url
            Layout.fillWidth: true
            iconName: "link"
            placeholderText: qsTr("Paste a link or a note name (e.g. Ideas.md)")
            onAccepted: apply.clicked()
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            AppButton {
                visible: Editor.link.length > 0
                text: qsTr("Remove")
                onClicked: {
                    Editor.removeLink()
                    popup.close()
                }
            }
            AppButton {
                visible: Editor.link.length > 0
                text: qsTr("Open")
                onClicked: {
                    App.openLink(Editor.link)
                    popup.close()
                }
            }
            Item { Layout.fillWidth: true }
            AppButton {
                id: apply
                kind: "primary"
                text: Editor.link.length > 0 ? qsTr("Update") : qsTr("Add link")
                enabled: url.text.trim().length > 0
                onClicked: {
                    Editor.setLink(url.text, "")
                    popup.close()
                }
            }
        }
    }

    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.fast } }
}
