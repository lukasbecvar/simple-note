import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

ScrollBar {
    id: bar
    policy: ScrollBar.AsNeeded
    minimumSize: 0.06
    padding: 2
    contentItem: Rectangle {
        implicitWidth: 6
        implicitHeight: 6
        radius: 3
        color: bar.pressed ? Qt.rgba(1, 1, 1, 0.28) : bar.hovered ? Qt.rgba(1, 1, 1, 0.2) : Qt.rgba(1, 1, 1, 0.12)
        opacity: bar.active || bar.hovered ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.normal } }
    }
    background: Item {}
}
