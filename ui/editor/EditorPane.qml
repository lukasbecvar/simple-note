import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import SimpleNote
import SimpleNote.Core

Rectangle {
    id: pane
    readonly property int columnWidth: Math.max(280, Math.min(Theme.editorMaxWidth, width - 96))
    readonly property int columnX: Math.round((width - columnWidth) / 2)
    signal newNoteRequested()
    color: Theme.editor

    function focusTitle() {
        title.forceActiveFocus()
        title.selectAll()
    }

    function focusEditor() {
        editor.textEdit.forceActiveFocus()
    }

    function requestLink(item) {
        if (Editor.plainText)
            return
        linkPopup.openFor(item || toolbar)
    }

    Connections {
        target: App
        // clicking a note in the sidebar does not take the focus from the title
        function onAboutToLeaveNote() {
            if (!title.activeFocus)
                return
            title.commit()
            pane.focusEditor()
        }
        function onNoteLoaded() {
            flick.contentY = 0
            editor.textEdit.cursorPosition = 0
            editor.textEdit.deselect()
            editor.syncSelection()
        }
    }

    Column {
        anchors.centerIn: parent
        visible: !App.hasCurrentNote
        spacing: 12
        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: "note"
            size: 40
            strokeWidth: 1.2
            color: Theme.textMuted
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("No note selected")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: 16
            font.weight: Font.Medium
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Pick a note in the sidebar or start a new one.")
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSize
        }
        AppButton {
            anchors.horizontalCenter: parent.horizontalCenter
            kind: "primary"
            text: qsTr("New note")
            onClicked: pane.newNoteRequested()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        visible: App.hasCurrentNote
        spacing: 0
        Item {
            Layout.fillWidth: true
            implicitHeight: header.implicitHeight
            ColumnLayout {
                id: header
                x: pane.columnX
                width: pane.columnWidth
                spacing: 0
                RowLayout {
                    Layout.topMargin: 22
                    Layout.fillWidth: true
                    spacing: 6
                    Icon {
                        visible: App.currentNoteExternal
                        name: "external"
                        size: 12
                        color: Theme.textMuted
                    }
                    Text {
                        Layout.fillWidth: true
                        text: App.currentNoteFolder.length > 0 ? App.currentNoteFolder.split("/").filter(part => part.length > 0).join("  /  ") : " "
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideMiddle
                    }
                    IconButton {
                        objectName: "pinButton"
                        implicitWidth: 24
                        implicitHeight: 24
                        iconName: "pin"
                        iconSize: 14
                        active: App.currentNotePinned
                        tooltip: (App.currentNotePinned ? qsTr("Unpin") : qsTr("Pin to top")) + "  (Ctrl+Shift+P)"
                        onClicked: App.togglePinned(App.currentNotePath)
                    }
                }

                TextInput {
                    id: title
                    objectName: "noteTitle"
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    color: Theme.text
                    selectionColor: Theme.selection
                    selectedTextColor: Theme.text
                    selectByMouse: true
                    clip: true
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeTitle
                    font.weight: Font.DemiBold
                    text: App.currentNoteName

                    function commit() {
                        const name = text.trim()
                        if (name.length > 0 && name !== App.currentNoteName)
                            App.rename(App.currentNotePath, name)
                        reset()
                    }

                    // a plain assignment would stop the title from following the open note
                    function reset() {
                        text = Qt.binding(() => App.currentNoteName)
                    }

                    onEditingFinished: commit()
                    Keys.onReturnPressed: pane.focusEditor()
                    Keys.onEnterPressed: pane.focusEditor()
                    Keys.onDownPressed: pane.focusEditor()
                    Keys.onEscapePressed: {
                        reset()
                        pane.focusEditor()
                    }

                    Text {
                        visible: title.text.length === 0
                        text: qsTr("Untitled")
                        color: Theme.textMuted
                        font: title.font
                    }
                }

                Row {
                    objectName: "plainTextLabel"
                    Layout.topMargin: 12
                    Layout.preferredHeight: toolbar.implicitHeight
                    visible: Editor.plainText
                    spacing: 8
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: typeLabel.implicitWidth + 12
                        height: 20
                        radius: Theme.radiusSmall
                        color: Theme.surface
                        border.color: Theme.border
                        Text {
                            id: typeLabel
                            anchors.centerIn: parent
                            text: "TXT"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 0.8
                        }
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Plain text — saved exactly as typed, without formatting")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }

                Flickable {
                    Layout.fillWidth: true
                    Layout.topMargin: 12
                    visible: !Editor.plainText
                    implicitHeight: toolbar.implicitHeight
                    contentWidth: toolbar.implicitWidth
                    interactive: contentWidth > width
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    FormatToolbar {
                        id: toolbar
                        x: -4
                        onActed: pane.focusEditor()
                        onLinkRequested: (button) => pane.requestLink(button)
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    implicitHeight: 1
                    color: Theme.border
                }

                ExternalChangeBanner {
                    Layout.fillWidth: true
                    Layout.topMargin: visible ? 12 : 0
                }
            }
        }

        Flickable {
            id: flick
            objectName: "editorFlick"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: Math.max(height, editor.y + editor.height + height * 0.35)
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: AppScrollBar {
                objectName: "editorScrollBar"
                // show the bar only when the text itself is longer than the view, not the extra space below it
                persistent: editor.y + editor.height > flick.height
                policy: persistent ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
            }
            WheelScroller { flickable: flick }

            function ensureVisible(r) {
                const top = editor.y + r.y - 24
                const bottom = editor.y + r.y + r.height + 48
                if (top < contentY)
                    contentY = Math.max(0, top)
                else if (bottom > contentY + height)
                    contentY = Math.min(contentHeight - height, bottom - height)
            }

            MouseArea {
                width: flick.contentWidth
                height: flick.contentHeight
                cursorShape: Qt.IBeamCursor
                onPressed: (event) => {
                    if (event.y > editor.y + editor.height) {
                        editor.textEdit.cursorPosition = editor.textEdit.length
                    } else {
                        const local = mapToItem(editor.textEdit, event.x, event.y)
                        editor.textEdit.cursorPosition = editor.textEdit.positionAt(local.x, local.y)
                    }
                    pane.focusEditor()
                }
            }

            MarkdownEditor {
                id: editor
                x: pane.columnX
                y: 22
                width: pane.columnWidth
                onLinkRequested: pane.requestLink(null)
                Connections {
                    target: editor.textEdit
                    function onCursorRectangleChanged() {
                        if (editor.textEdit.activeFocus)
                            flick.ensureVisible(editor.textEdit.cursorRectangle)
                    }
                }
            }
        }
    }

    LinkPopup {
        id: linkPopup
        parent: pane
        onFinished: pane.focusEditor()
    }
}
