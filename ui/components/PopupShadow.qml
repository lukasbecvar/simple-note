import QtQuick

Item {
    id: shadow
    property real radius: 6
    property int spread: 4
    anchors.fill: parent
    z: -1

    Repeater {
        model: shadow.spread
        Rectangle {
            required property int index
            readonly property int grow: (index + 1) * 2
            anchors.fill: parent
            anchors.margins: -grow
            anchors.topMargin: -grow + 2
            anchors.bottomMargin: -grow - 2
            radius: shadow.radius + grow
            color: Qt.rgba(0, 0, 0, 0.16 - index * 0.035)
        }
    }
}
