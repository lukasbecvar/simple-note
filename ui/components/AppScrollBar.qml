import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

ScrollBar {
    id: bar
    // keep the bar visible while idle instead of fading it out
    property bool persistent: false
    readonly property bool shown: bar.active || bar.hovered || (bar.persistent && bar.size < 1)
    policy: ScrollBar.AsNeeded
    minimumSize: 0.06
    padding: 2
    contentItem: Rectangle {
        implicitWidth: 6
        implicitHeight: 6
        radius: 3
        color: bar.pressed ? Qt.rgba(1, 1, 1, 0.28) : bar.hovered ? Qt.rgba(1, 1, 1, 0.2) : Qt.rgba(1, 1, 1, bar.persistent ? 0.16 : 0.12)
        opacity: bar.shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.normal } }
    }
    background: Rectangle {
        color: Qt.rgba(1, 1, 1, 0.03)
        visible: bar.persistent && bar.size < 1
    }
}
