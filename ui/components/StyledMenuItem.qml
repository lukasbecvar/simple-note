import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

MenuItem {
    id: item
    property string iconName
    property string shortcutText
    property bool danger: false
    implicitHeight: 28
    leftPadding: 8
    rightPadding: 10
    hoverEnabled: true

    contentItem: Item {
        implicitWidth: row.implicitWidth
        Row {
            id: row
            anchors.verticalCenter: parent.verticalCenter
            spacing: 9
            Item {
                width: 16
                height: 16
                anchors.verticalCenter: parent.verticalCenter
                Icon {
                    anchors.centerIn: parent
                    visible: item.iconName.length > 0
                    name: item.iconName
                    size: 15
                    color: item.danger && item.highlighted ? Theme.danger : item.enabled ? Theme.textSecondary : Theme.textMuted
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: item.text
                color: !item.enabled ? Theme.textMuted : item.danger && item.highlighted ? Theme.danger : Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSize
            }
        }
        Text {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: item.shortcutText
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
        }
    }

    background: Rectangle {
        radius: Theme.radiusSmall
        color: item.highlighted ? Theme.hover : "transparent"
    }
}
