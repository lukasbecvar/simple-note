import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

// Text button. `kind`: "primary", "secondary" or "danger".
AbstractButton {
    id: control
    property string kind: "secondary"
    implicitWidth: Math.max(72, label.implicitWidth + 28)
    implicitHeight: 32
    hoverEnabled: true
    focusPolicy: Qt.TabFocus

    background: Rectangle {
        radius: Theme.radius
        color: {
            if (control.kind === "primary")
                return control.down ? Qt.darker(Theme.accent, 1.15) : control.hovered ? Qt.lighter(Theme.accent, 1.07) : Theme.accent
            if (control.kind === "danger")
                return control.down ? Qt.darker(Theme.dangerStrong, 1.15) : control.hovered ? Qt.lighter(Theme.dangerStrong, 1.1) : Theme.dangerStrong
            return control.down ? Theme.pressed : control.hovered ? "#333333" : Theme.surface
        }
        border.color: control.kind === "secondary" ? Theme.border : "transparent"
        border.width: 1
        Behavior on color { ColorAnimation { duration: Theme.fast } }

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: Theme.radius + 3
            color: "transparent"
            border.color: Theme.accent
            border.width: 1
            opacity: control.visualFocus ? 0.8 : 0
        }
    }

    contentItem: Text {
        id: label
        text: control.text
        color: control.kind === "primary" ? "#1b1b1b" : control.kind === "danger" ? "#ffffff" : Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSize
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
