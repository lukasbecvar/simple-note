import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

AbstractButton {
    id: control
    property string iconName
    property bool isClose: false
    implicitWidth: 46
    implicitHeight: Theme.titleBarHeight
    hoverEnabled: true
    focusPolicy: Qt.NoFocus

    background: Rectangle {
        color: control.isClose
               ? (control.down ? "#a8352a" : control.hovered ? "#c42b1c" : "transparent")
               : (control.down ? Theme.pressed : control.hovered ? Theme.hover : "transparent")
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: control.iconName
            size: 16
            strokeWidth: 1.3
            color: control.isClose && control.hovered ? "#ffffff" : control.hovered ? Theme.text : Theme.textSecondary
        }
    }
}
