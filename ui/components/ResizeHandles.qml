import QtQuick

Item {
    id: root
    required property var window
    property int thickness: 5
    property int corner: 12
    anchors.fill: parent

    component Edge: MouseArea {
        property int edges: 0
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        onPressed: root.window.startSystemResize(edges)
    }

    Edge { edges: Qt.LeftEdge; cursorShape: Qt.SizeHorCursor
        x: 0; y: root.corner; width: root.thickness; height: parent.height - 2 * root.corner }
    Edge { edges: Qt.RightEdge; cursorShape: Qt.SizeHorCursor
        x: parent.width - root.thickness; y: root.corner; width: root.thickness; height: parent.height - 2 * root.corner }
    Edge { edges: Qt.TopEdge; cursorShape: Qt.SizeVerCursor
        x: root.corner; y: 0; width: parent.width - 2 * root.corner; height: root.thickness }
    Edge { edges: Qt.BottomEdge; cursorShape: Qt.SizeVerCursor
        x: root.corner; y: parent.height - root.thickness; width: parent.width - 2 * root.corner; height: root.thickness }
    Edge { edges: Qt.TopEdge | Qt.LeftEdge; cursorShape: Qt.SizeFDiagCursor
        x: 0; y: 0; width: root.corner; height: root.corner }
    Edge { edges: Qt.TopEdge | Qt.RightEdge; cursorShape: Qt.SizeBDiagCursor
        x: parent.width - root.corner; y: 0; width: root.corner; height: root.corner }
    Edge { edges: Qt.BottomEdge | Qt.LeftEdge; cursorShape: Qt.SizeBDiagCursor
        x: 0; y: parent.height - root.corner; width: root.corner; height: root.corner }
    Edge { edges: Qt.BottomEdge | Qt.RightEdge; cursorShape: Qt.SizeFDiagCursor
        x: parent.width - root.corner; y: parent.height - root.corner; width: root.corner; height: root.corner }
}
