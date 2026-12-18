import QtQuick
import SimpleNote

Rectangle {
    id: toast
    property alias text: label.text

    function show(message) {
        label.text = message
        hideTimer.restart()
        state = "shown"
    }

    width: Math.min(label.implicitWidth + 32, parent.width - 48)
    height: label.implicitHeight + 18
    radius: Theme.radius
    color: Theme.surfaceRaised
    border.color: Theme.border
    anchors.horizontalCenter: parent.horizontalCenter
    y: parent.height
    opacity: 0
    visible: opacity > 0

    states: State {
        name: "shown"
        PropertyChanges { target: toast; y: toast.parent.height - toast.height - 44; opacity: 1 }
    }
    transitions: Transition {
        NumberAnimation { properties: "y,opacity"; duration: Theme.normal; easing.type: Easing.OutCubic }
    }

    Text {
        id: label
        anchors.centerIn: parent
        width: Math.min(implicitWidth, toast.parent.width - 80)
        wrapMode: Text.Wrap
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSize
    }

    Timer {
        id: hideTimer
        interval: 4500
        onTriggered: toast.state = ""
    }

    MouseArea {
        anchors.fill: parent
        onClicked: toast.state = ""
    }
}
