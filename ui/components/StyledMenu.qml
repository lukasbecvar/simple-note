import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

Menu {
    id: menu
    popupType: Popup.Item
    padding: 4
    implicitWidth: 220
    modal: false
    dim: false

    background: Rectangle {
        implicitWidth: 220
        color: Theme.surface
        border.color: Theme.border
        radius: Theme.radius
        PopupShadow { radius: Theme.radius }
    }

    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.fast } }
}
