import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

TextField {
    id: control
    property string iconName
    implicitHeight: 30
    leftPadding: iconName.length > 0 ? 30 : 10
    rightPadding: 10
    color: Theme.text
    placeholderTextColor: Theme.textMuted
    selectionColor: Theme.selection
    selectedTextColor: Theme.text
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSize
    selectByMouse: true
    verticalAlignment: TextInput.AlignVCenter

    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: control.activeFocus ? Qt.darker(Theme.accent, 1.6) : "transparent"
        border.width: 1
        Behavior on border.color { ColorAnimation { duration: Theme.fast } }
        Icon {
            visible: control.iconName.length > 0
            anchors.left: parent.left
            anchors.leftMargin: 9
            anchors.verticalCenter: parent.verticalCenter
            name: control.iconName
            size: 14
            color: control.activeFocus ? Theme.textSecondary : Theme.textMuted
        }
    }
}
