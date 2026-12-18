import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

AbstractButton {
    id: control
    property string iconName
    property string label
    property bool labelBold: false
    property bool labelItalic: false
    property bool labelUnderline: false
    property bool labelStrike: false
    property string tooltip
    property bool active: false
    property int iconSize: 16
    readonly property color foreground: !enabled ? Theme.textMuted : active ? Theme.accent : hovered ? Theme.text : Theme.textSecondary
    implicitWidth: Math.max(28, (label.length > 0 ? labelText.implicitWidth + 14 : 28))
    implicitHeight: 28
    hoverEnabled: true
    focusPolicy: Qt.NoFocus

    background: Rectangle {
        radius: Theme.radiusSmall
        color: control.down ? Theme.pressed
             : control.active ? Theme.accentSoft
             : control.hovered ? Theme.hover : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.fast } }
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            visible: control.iconName.length > 0
            name: control.iconName
            size: control.iconSize
            color: control.foreground
        }
        Text {
            id: labelText
            anchors.centerIn: parent
            visible: control.label.length > 0
            text: control.label
            color: control.foreground
            font.family: Theme.fontFamily
            font.pixelSize: 13
            font.weight: control.labelBold ? Font.Bold : Font.Medium
            font.italic: control.labelItalic
            font.underline: control.labelUnderline
            font.strikeout: control.labelStrike
        }
    }

    AppToolTip {
        visible: control.hovered && control.tooltip.length > 0
        text: control.tooltip
    }
}
