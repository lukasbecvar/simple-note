import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

Popup {
    id: dialog
    property string title
    popupType: Popup.Item
    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 22
    topPadding: 18
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.45)
        Behavior on opacity { NumberAnimation { duration: Theme.normal } }
    }

    background: Rectangle {
        color: Theme.sidebar
        border.color: Theme.border
        radius: 10
        PopupShadow { radius: 10 }
    }

    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.normal }
            NumberAnimation { property: "scale"; from: 0.97; to: 1; duration: Theme.normal; easing.type: Easing.OutCubic }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.fast } }
}
