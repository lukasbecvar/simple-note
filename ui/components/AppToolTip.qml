import QtQuick
import QtQuick.Controls.Basic
import SimpleNote

ToolTip {
    id: tip
    popupType: Popup.Item
    delay: 600
    timeout: 6000
    padding: 6
    leftPadding: 9
    rightPadding: 9

    contentItem: Text {
        text: tip.text
        color: Theme.text
        font.pixelSize: Theme.fontSizeSmall
        font.family: Theme.fontFamily
    }
    
    background: Rectangle {
        color: Theme.surfaceRaised
        border.color: Theme.border
        radius: Theme.radiusSmall
    }

    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.fast } }
}
