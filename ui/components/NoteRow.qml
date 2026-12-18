import QtQuick
import QtQuick.Controls.Basic
import SimpleNote
import SimpleNote.Core

Item {
    id: row
    required property int index
    required property string name
    required property string path
    required property bool isFolder
    required property int depth
    required property bool expanded
    required property bool hasChildren
    required property string subtitle
    required property bool plainText
    required property bool pinned
    required property bool external
    required property string section
    property bool renaming: false
    property bool collapsed: false
    property bool reorderable: false
    property bool reordering: false
    readonly property bool current: !isFolder && path === App.currentNotePath

    signal clicked()
    signal contextMenuRequested(real x, real y)
    signal renameFinished(string newName)
    signal renameCancelled()
    signal pinToggled()
    signal reorderStarted()
    signal reorderMoved(real viewY)
    signal reorderFinished()

    width: ListView.view ? ListView.view.width : 200
    height: collapsed ? 0 : subtitle.length > 0 ? 44 : Theme.rowHeight
    visible: !collapsed

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        anchors.topMargin: 1
        anchors.bottomMargin: 1
        radius: Theme.radiusSmall
        color: row.reordering ? Theme.surfaceRaised
             : row.current ? Theme.accentSoft
             : mouse.containsMouse ? Theme.hover : "transparent"
        border.color: row.reordering ? Theme.accent : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.fast } }

        Rectangle {
            visible: row.current
            width: 2
            height: parent.height - 10
            radius: 1
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.accent
        }
    }

    Row {
        id: content
        anchors.verticalCenter: parent.verticalCenter
        x: 12 + row.depth * 16
        width: parent.width - x - (row.isFolder ? 12 : 34)
        spacing: 5

        Item {
            objectName: row.isFolder ? "folderChevron" : ""
            width: 16
            height: 16
            anchors.verticalCenter: parent.verticalCenter
            Icon {
                anchors.centerIn: parent
                visible: row.isFolder
                name: row.expanded ? "chevronDown" : "chevronRight"
                size: 16
                color: mouse.containsMouse ? Theme.text : Theme.textSecondary
            }
        }

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: row.isFolder ? (row.expanded ? "folderOpen" : "folder") : row.external ? "noteOpen" : "note"
            size: 16
            color: row.current ? Theme.accent : row.isFolder ? "#b59a6e" : Theme.textSecondary
        }

        Item {
            width: content.width - 16 - 16 - 2 * content.spacing
            height: row.height
            anchors.verticalCenter: parent.verticalCenter

            Column {
                visible: !row.renaming
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                spacing: 1
                Row {
                    width: parent.width
                    spacing: 0
                    Text {
                        width: Math.min(implicitWidth, parent.width - typeSuffix.width)
                        text: row.name
                        elide: Text.ElideRight
                        color: row.current ? Theme.text : mouse.containsMouse ? Theme.text : "#cfcfcf"
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSize
                    }
                    Text {
                        id: typeSuffix
                        visible: row.plainText
                        width: visible ? implicitWidth : 0
                        text: ".txt"
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSize
                    }
                }
                Text {
                    visible: row.subtitle.length > 0
                    width: parent.width
                    text: row.external ? row.subtitle : row.subtitle.split("/").join(" / ")
                    elide: Text.ElideMiddle
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                }
            }

            TextField {
                id: editor
                objectName: "renameField"
                visible: row.renaming
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: 24
                padding: 4
                leftPadding: 5
                text: row.name
                color: Theme.text
                selectionColor: Theme.selection
                selectedTextColor: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSize
                background: Rectangle {
                    color: Theme.background
                    border.color: Theme.accent
                    radius: 3
                }
                property bool done: false
                property double startedAt: 0
                function begin() {
                    done = false
                    startedAt = Date.now()
                    text = row.name
                    forceActiveFocus()
                    selectAll()
                }
                onVisibleChanged: if (visible) Qt.callLater(begin)
                Component.onCompleted: if (visible) Qt.callLater(begin)
                onAccepted: finish(true)
                Keys.onEscapePressed: finish(false)
                onActiveFocusChanged: {
                    if (activeFocus || !visible || done)
                        return
                    if (Date.now() - startedAt < 500) {
                        Qt.callLater(forceActiveFocus)
                        return
                    }
                    finish(true)
                }
                function finish(accept) {
                    if (done)
                        return
                    done = true
                    if (accept && text.trim().length > 0 && text.trim() !== row.name)
                        row.renameFinished(text.trim())
                    else
                        row.renameCancelled()
                }
            }
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: !row.renaming
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        pressAndHoldInterval: 350
        cursorShape: dragging ? Qt.ClosedHandCursor : Qt.ArrowCursor
        property bool dragging: false
        function viewY(event) {
            return mapToItem(row.ListView.view, event.x, event.y).y
        }
        onPressAndHold: (event) => {
            if (event.button !== Qt.LeftButton || !row.reorderable) {
                event.accepted = false // a slow click still clicks
                return
            }
            dragging = true
            preventStealing = true
            row.reorderStarted()
            row.reorderMoved(viewY(event))
        }
        onPositionChanged: (event) => {
            if (dragging)
                row.reorderMoved(viewY(event))
        }
        onReleased: {
            if (!dragging)
                return
            dragging = false
            preventStealing = false
            row.reorderFinished()
        }
        onCanceled: {
            if (!dragging)
                return
            dragging = false
            preventStealing = false
            row.reorderFinished()
        }
        onClicked: (event) => {
            if (event.button === Qt.RightButton)
                row.contextMenuRequested(event.x, event.y)
            else
                row.clicked()
        }
    }

    Item {
        id: pinButton
        objectName: "pinButton"
        visible: !row.isFolder && !row.renaming && (row.pinned || mouse.containsMouse || pinMouse.containsMouse)
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        width: 22
        height: 22

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusSmall
            color: pinMouse.containsMouse ? Theme.hover : "transparent"
        }
        Icon {
            anchors.centerIn: parent
            name: "pin"
            size: 13
            color: pinMouse.containsMouse ? Theme.text : row.pinned ? Theme.accent : Theme.textMuted
        }
        MouseArea {
            id: pinMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: row.pinToggled()
        }
        AppToolTip {
            visible: pinMouse.containsMouse
            text: row.pinned ? qsTr("Unpin") : qsTr("Pin to top")
        }
    }
}
