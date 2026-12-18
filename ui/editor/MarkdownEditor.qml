import QtQuick
import QtQuick.Controls.Basic
import SimpleNote
import SimpleNote.Core

Item {
    id: root
    property alias textEdit: edit
    signal linkRequested()
    implicitHeight: edit.implicitHeight

    function pasteNormalized() {
        const from = Math.min(edit.selectionStart, edit.selectionEnd)
        edit.paste()
        Editor.normalizeRange(from, edit.cursorPosition)
    }

    function syncSelection() {
        Editor.setSelection(edit.cursorPosition, edit.selectionStart, edit.selectionEnd)
    }

    Repeater {
        model: Editor.decorations
        delegate: Item {
            id: deco
            required property var modelData
            readonly property string type: modelData.type
            readonly property rect startRect: {
                edit.contentHeight; edit.width; edit.font.pixelSize
                return edit.positionToRectangle(Math.min(modelData.start, edit.length))
            }
            readonly property rect endRect: {
                edit.contentHeight; edit.width; edit.font.pixelSize
                return edit.positionToRectangle(Math.min(modelData.end, edit.length))
            }
            Rectangle {
                visible: deco.type === "quote"
                x: (deco.modelData.depth - 1) * 18 + 1
                y: deco.startRect.y + 2
                width: 3
                height: deco.endRect.y + deco.endRect.height - deco.startRect.y - 4
                radius: 1.5
                color: Theme.quoteBar
            }
            Rectangle {
                visible: deco.type === "code"
                x: (deco.modelData.depth || 0) * 18 - 12
                y: deco.startRect.y - 9
                width: edit.width - x + 12
                height: deco.endRect.y + deco.endRect.height - deco.startRect.y + 18
                radius: Theme.radius
                color: Theme.codeBackground
                border.color: "#2e2e2e"
            }

            Rectangle {
                visible: deco.type === "rule"
                x: 0
                y: deco.startRect.y + deco.startRect.height / 2
                width: edit.width
                height: 1
                color: Theme.border
            }
        }
    }

    TextEdit {
        id: edit
        objectName: "noteTextEdit"
        width: parent.width
        textFormat: TextEdit.RichText
        wrapMode: TextEdit.Wrap
        selectByMouse: true
        persistentSelection: true
        mouseSelectionMode: TextEdit.SelectCharacters
        color: Theme.text
        selectionColor: Theme.selection
        selectedTextColor: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.editorFontSize
        cursorDelegate: Rectangle {
            width: 2
            color: Theme.accent
            visible: edit.activeFocus && edit.selectionStart === edit.selectionEnd
            SequentialAnimation on opacity {
                running: edit.activeFocus
                loops: Animation.Infinite
                NumberAnimation { to: 1; duration: 0 }
                PauseAnimation { duration: 550 }
                NumberAnimation { to: 0; duration: 120 }
                PauseAnimation { duration: 350 }
                NumberAnimation { to: 1; duration: 120 }
            }
        }

        Component.onCompleted: Editor.attach(edit.textDocument)
        onCursorPositionChanged: root.syncSelection()
        onSelectionStartChanged: root.syncSelection()
        onSelectionEndChanged: root.syncSelection()

        Keys.onPressed: (event) => {
            const ctrl = (event.modifiers & Qt.ControlModifier) !== 0
            const shift = (event.modifiers & Qt.ShiftModifier) !== 0
            const alt = (event.modifiers & Qt.AltModifier) !== 0

            if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !ctrl && !alt) {
                event.accepted = Editor.handleReturn(shift)
                return
            }
            if (event.key === Qt.Key_Backspace && !ctrl && !alt && !shift) {
                event.accepted = Editor.handleBackspace()
                return
            }
            if (event.key === Qt.Key_Tab && !ctrl) {
                event.accepted = Editor.handleTab(false)
                return
            }
            if (event.key === Qt.Key_Backtab) {
                Editor.handleTab(true)
                event.accepted = true
                return
            }
            if (event.matches(StandardKey.Paste)) {
                root.pasteNormalized()
                event.accepted = true
                return
            }
            if (!ctrl || alt)
                return
            switch (event.key) {
                case Qt.Key_B:
                    Editor.toggleStyle(Editor.Bold)
                    break
                case Qt.Key_I:
                    Editor.toggleStyle(Editor.Italic)
                    break
                case Qt.Key_U:
                    Editor.toggleStyle(Editor.Underline)
                    break
                case Qt.Key_E:
                    Editor.toggleStyle(Editor.Code)
                    break
                case Qt.Key_K:
                    root.linkRequested()
                    break
                case Qt.Key_X:
                    if (!shift)
                        return
                    Editor.toggleStyle(Editor.Strikethrough)
                    break
                case Qt.Key_Q:
                    if (!shift)
                        return
                    Editor.toggleQuote()
                    break
                case Qt.Key_C:
                    if (!shift)
                        return
                    Editor.toggleCodeBlock()
                    break
                default:
                    return
            }
            event.accepted = true
        }

        TapHandler {
            acceptedButtons: Qt.LeftButton
            gesturePolicy: TapHandler.DragThreshold
            onTapped: (eventPoint, button) => {
                const p = eventPoint.position
                const pos = edit.positionAt(p.x, p.y)
                if ((point.modifiers & Qt.ControlModifier) !== 0) {
                    const link = edit.linkAt(p.x, p.y)
                    if (link.length > 0)
                        App.openLink(link)
                    return
                }
                if (Editor.isTaskItemAt(pos)) {
                    const r = edit.positionToRectangle(Editor.blockStartAt(pos))
                    if (p.x < r.x && p.x > r.x - 30 && p.y >= r.y - 2 && p.y <= r.y + r.height + 2)
                        Editor.toggleTaskAt(pos)
                }
            }
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: (eventPoint) => {
                contextMenu.popup(edit, eventPoint.position.x, eventPoint.position.y)
            }
        }

        HoverHandler {
            id: hover
            cursorShape: edit.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.IBeamCursor
        }

        AppToolTip {
            visible: edit.hoveredLink.length > 0
            text: edit.hoveredLink + "\n" + qsTr("Ctrl+click to open")
            x: hover.point.position.x + 12
            y: hover.point.position.y + 18
        }
    }

    Repeater {
        model: Editor.decorations
        delegate: Item {
            id: box
            required property var modelData
            readonly property rect startRect: {
                edit.contentHeight; edit.width; edit.font.pixelSize
                return edit.positionToRectangle(Math.min(modelData.start, edit.length))
            }
            visible: modelData.type === "task"
            Rectangle {
                x: box.startRect.x - 10
                y: box.startRect.y + 2
                width: 8
                height: Math.max(0, box.startRect.height - 4)
                color: Theme.editor
            }
            Item {
                x: box.startRect.x - 30
                y: box.startRect.y - 2
                width: 30
                height: box.startRect.height + 4
                HoverHandler {
                    id: boxHover
                    enabled: box.visible
                    cursorShape: Qt.PointingHandCursor
                }
            }
            Rectangle {
                readonly property bool checked: box.modelData.checked === true
                width: 15
                height: 15
                radius: 4
                x: box.startRect.x - 25
                y: box.startRect.y + Math.round((box.startRect.height - height) / 2)
                color: checked ? Theme.accent : Theme.editor
                border.color: checked ? Theme.accent : boxHover.hovered ? Theme.accent : "#6a6a6a"
                border.width: 1.5
                Behavior on color { ColorAnimation { duration: Theme.fast } }

                Icon {
                    anchors.centerIn: parent
                    visible: parent.checked
                    name: "check"
                    size: 11
                    strokeWidth: 2
                    color: "#1b1b1b"
                }
            }
        }
    }

    StyledMenu {
        id: contextMenu
        StyledMenuItem {
            text: qsTr("Cut")
            shortcutText: "Ctrl+X"
            enabled: edit.selectedText.length > 0
            onTriggered: edit.cut()
        }
        StyledMenuItem {
            text: qsTr("Copy")
            shortcutText: "Ctrl+C"
            enabled: edit.selectedText.length > 0
            onTriggered: edit.copy()
        }
        StyledMenuItem {
            text: qsTr("Paste")
            shortcutText: "Ctrl+V"
            enabled: edit.canPaste
            onTriggered: root.pasteNormalized()
        }
        StyledMenuSeparator {}
        StyledMenuItem {
            text: qsTr("Bold")
            shortcutText: "Ctrl+B"
            enabled: !Editor.plainText
            onTriggered: Editor.toggleStyle(Editor.Bold)
        }
        StyledMenuItem {
            text: qsTr("Italic")
            shortcutText: "Ctrl+I"
            enabled: !Editor.plainText
            onTriggered: Editor.toggleStyle(Editor.Italic)
        }
        StyledMenuItem {
            text: Editor.link.length > 0 ? qsTr("Edit link…") : qsTr("Add link…")
            iconName: "link"
            shortcutText: "Ctrl+K"
            enabled: !Editor.plainText
            onTriggered: root.linkRequested()
        }
        StyledMenuItem {
            visible: Editor.link.length > 0
            height: visible ? implicitHeight : 0
            text: qsTr("Open link")
            iconName: "external"
            onTriggered: App.openLink(Editor.link)
        }
        StyledMenuItem {
            text: qsTr("Clear formatting")
            iconName: "clear"
            enabled: !Editor.plainText
            onTriggered: Editor.clearFormatting()
        }
        StyledMenuSeparator {}
        StyledMenuItem {
            text: qsTr("Select all")
            shortcutText: "Ctrl+A"
            onTriggered: edit.selectAll()
        }
    }
}
