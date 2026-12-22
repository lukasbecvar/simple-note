import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import SimpleNote
import SimpleNote.Core

Rectangle {
    id: sidebar
    property string renamingPath: ""
    property string reorderPath: ""
    property int reorderTarget: -1
    property var collapsedSections: String(AppSettings.value("collapsedSections", "")).split(",").filter(name => name.length > 0)

    signal noteCreated()
    signal deleteRequested(string path, string name, bool isFolder)
    signal importRequested()
    color: Theme.sidebar

    function focusSearch() {
        search.forceActiveFocus()
        search.selectAll()
    }

    function rename(path) {
        App.notes.filter = ""
        search.text = ""
        renamingPath = path
        const row = App.notes.rowOf(path)
        if (row >= 0)
            list.positionViewAtIndex(row, ListView.Contain)
    }

    // `type`: "md" (default) or "txt".
    function createNote(folder, type) {
        App.notes.filter = ""
        search.text = ""
        if (App.createNote(folder || "", type || "md").length > 0)
            sidebar.noteCreated()
    }

    // External notes are only taken off the list, never deleted.
    function removeOrDelete(path, name, isFolder) {
        if (App.isExternal(path))
            App.removeExternal(path)
        else
            sidebar.deleteRequested(path, name, isFolder)
    }

    function isCollapsed(section) {
        return App.notes.hasSections && section.length > 0 && collapsedSections.indexOf(section) >= 0
    }

    function toggleSection(section) {
        const names = collapsedSections.filter(name => name !== section)
        if (names.length === collapsedSections.length)
            names.push(section)
        collapsedSections = names
        AppSettings.setValue("collapsedSections", names.join(","))
    }

    // Insertion index among the pinned rows for a point in the view.
    function pinnedInsertionAt(viewY) {
        const n = App.notes.pinnedCount
        const y = viewY + list.contentY
        for (let i = 0; i < n; ++i) {
            const item = list.itemAtIndex(i)
            if (item && y < item.y + item.height / 2)
                return i
        }
        return n
    }

    // Top of the gap at an insertion index, in view coordinates.
    function pinnedGapY(target) {
        const n = App.notes.pinnedCount
        if (n === 0 || target < 0)
            return -1
        const item = list.itemAtIndex(Math.min(target, n - 1))
        if (!item)
            return -1
        return (target < n ? item.y : item.y + item.height) - list.contentY
    }

    function finishReorder() {
        const from = App.notes.rowOf(reorderPath)
        const target = reorderTarget
        const path = reorderPath
        reorderPath = ""
        reorderTarget = -1
        list.interactive = true
        if (from < 0 || target < 0 || target === from || target === from + 1)
            return
        App.movePinned(path, target > from ? target - 1 : target)
    }

    function movePinnedBy(path, delta) {
        const row = App.notes.rowOf(path)
        if (row >= 0 && row + delta >= 0 && row + delta < App.notes.pinnedCount)
            App.movePinned(path, row + delta)
    }

    function createFolder(folder) {
        App.notes.filter = ""
        search.text = ""
        const created = App.createFolder(folder || "")
        if (created.length > 0)
            rename(created)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 8
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 8
            spacing: 2

            Text {
                text: qsTr("NOTES")
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: 11
                font.weight: Font.DemiBold
                font.letterSpacing: 1.1
                Layout.fillWidth: true
            }
            IconButton {
                implicitWidth: 32
                implicitHeight: 32
                iconSize: 19
                iconName: "notePlus"
                tooltip: qsTr("New note") + "  (Ctrl+N)"
                onClicked: sidebar.createNote("")
            }
            IconButton {
                implicitWidth: 32
                implicitHeight: 32
                iconSize: 19
                iconName: "folderPlus"
                tooltip: qsTr("New folder") + "  (Ctrl+Shift+N)"
                onClicked: sidebar.createFolder("")
            }
            IconButton {
                objectName: "importButton"
                implicitWidth: 32
                implicitHeight: 32
                iconSize: 19
                iconName: "import"
                tooltip: qsTr("Open a file from elsewhere") + "  (Ctrl+O)"
                onClicked: sidebar.importRequested()
            }
        }

        AppTextField {
            id: search
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            iconName: "search"
            placeholderText: qsTr("Search notes")
            onTextChanged: App.notes.filter = text
            Keys.onEscapePressed: {
                text = ""
                focus = false
            }
            Keys.onDownPressed: list.forceActiveFocus()
            onAccepted: {
                if (App.notes.count > 0 && App.notes.filter.length > 0) {
                    const first = list.itemAtIndex(0)
                    if (first && !first.isFolder)
                        App.openNote(first.path)
                }
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: App.notes
            boundsBehavior: Flickable.StopAtBounds
            keyNavigationEnabled: true
            currentIndex: -1
            Component.onCompleted: selectCurrentNote()

            // rows have to exist before one is selected: ListView creates the current row first and gives it a section header of its own
            function selectCurrentNote() {
                forceLayout()
                currentIndex = App.notes.rowOf(App.currentNotePath)
            }
            Connections {
                target: App
                function onCurrentNoteChanged() { list.selectCurrentNote() }
            }
            Connections {
                target: App.notes
                function onModelAboutToBeReset() { list.currentIndex = -1 }
                function onModelReset() { Qt.callLater(list.selectCurrentNote) }
            }
            highlightFollowsCurrentItem: false
            ScrollBar.vertical: AppScrollBar {}
            WheelScroller { flickable: list }

            // headers for pinned notes, files from elsewhere and the folder tree, shown only when there is more than the tree
            section.property: "section"
            section.criteria: ViewSection.FullString
            section.delegate: Item {
                id: header
                required property string section
                readonly property bool collapsed: sidebar.isCollapsed(section)
                objectName: height > 0 ? "sectionHeader_" + section : ""
                width: list.width
                height: App.notes.hasSections && section.length > 0 ? 28 : 0
                // ListView sets `visible` of section items itself, so a header
                // without height has to drop its content to draw nothing.
                clip: true
                Loader {
                    anchors.fill: parent
                    active: header.height > 0
                    sourceComponent: Item {
                        Rectangle {
                            anchors.fill: parent
                            anchors.leftMargin: 6
                            anchors.rightMargin: 6
                            anchors.topMargin: 4
                            radius: Theme.radiusSmall
                            color: headerMouse.containsMouse ? Theme.hover : "transparent"
                        }
                        Row {
                            anchors.left: parent.left
                            anchors.leftMargin: 10
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 6
                            spacing: 4
                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                name: header.collapsed ? "chevronRight" : "chevronDown"
                                size: 11
                                color: Theme.textMuted
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: header.section === "pinned" ? qsTr("PINNED")
                                    : header.section === "external" ? qsTr("OTHER FILES")
                                    : qsTr("MY NOTES")
                                color: headerMouse.containsMouse ? Theme.textSecondary : Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1.0
                            }
                        }
                    }
                }
                MouseArea {
                    id: headerMouse
                    enabled: header.height > 0
                    anchors.fill: parent
                    anchors.topMargin: 4
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: sidebar.toggleSection(header.section)
                }
            }

            delegate: NoteRow {
                renaming: sidebar.renamingPath === path
                collapsed: sidebar.isCollapsed(section)
                reorderable: pinned && index < App.notes.pinnedCount && App.notes.pinnedCount > 1
                reordering: sidebar.reorderPath === path
                onReorderStarted: {
                    list.interactive = false
                    sidebar.reorderPath = path
                }
                onReorderMoved: (viewY) => sidebar.reorderTarget = sidebar.pinnedInsertionAt(viewY)
                onReorderFinished: sidebar.finishReorder()
                onClicked: {
                    if (isFolder)
                        App.notes.toggleExpanded(index)
                    else
                        App.openNote(path)
                }
                onContextMenuRequested: (mx, my) => {
                    rowMenu.path = path
                    rowMenu.name = name
                    rowMenu.isFolder = isFolder
                    rowMenu.pinned = pinned
                    rowMenu.external = external
                    rowMenu.popup(this, mx, my)
                }
                onPinToggled: App.togglePinned(path)
                onRenameFinished: (newName) => {
                    sidebar.renamingPath = ""
                    App.rename(path, newName)
                }
                onRenameCancelled: sidebar.renamingPath = ""
            }

            Keys.onPressed: (event) => {
                const item = currentItem
                if (!item)
                    return
                if (event.key === Qt.Key_F2) {
                    sidebar.rename(item.path)
                    event.accepted = true
                } else if (item.reorderable && (event.modifiers & Qt.AltModifier)
                           && (event.key === Qt.Key_Up || event.key === Qt.Key_Down)) {
                    sidebar.movePinnedBy(item.path, event.key === Qt.Key_Up ? -1 : 1)
                    event.accepted = true
                } else if (event.key === Qt.Key_Delete) {
                    sidebar.removeOrDelete(item.path, item.name, item.isFolder)
                    event.accepted = true
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    if (item.isFolder)
                        App.notes.toggleExpanded(currentIndex)
                    else
                        App.openNote(item.path)
                    event.accepted = true
                }
            }

            MouseArea {
                objectName: "sidebarEmptyArea"
                parent: list
                z: 2
                x: 0
                width: list.width
                y: Math.max(0, Math.min(list.height, list.contentHeight - (list.contentY - list.originY)))
                height: list.height - y
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: (event) => {
                    if (event.button === Qt.RightButton)
                        emptyMenu.popup(this, event.x, event.y)
                }
                onDoubleClicked: (event) => {
                    if (event.button === Qt.LeftButton)
                        sidebar.createNote("")
                }
            }

            Rectangle {
                objectName: "pinnedDropIndicator"
                readonly property real gapY: sidebar.pinnedGapY(sidebar.reorderTarget)
                visible: sidebar.reorderPath.length > 0 && gapY >= 0
                parent: list
                z: 3
                x: 12
                width: list.width - 24
                height: 2
                radius: 1
                y: gapY - 1
                color: Theme.accent
            }

            Text {
                anchors.centerIn: parent
                width: parent.width - 40
                visible: list.count === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: App.notes.filter.length > 0 ? qsTr("No notes match “%1”").arg(App.notes.filter) : qsTr("No notes yet.\nCreate one with Ctrl+N.")
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSize
                lineHeight: 1.3
            }
        }
    }

    StyledMenu {
        id: rowMenu
        objectName: "rowMenu"
        property string path
        property string name
        property bool isFolder
        property bool pinned
        property bool external

        StyledMenuItem {
            visible: rowMenu.isFolder
            height: visible ? implicitHeight : 0
            text: qsTr("New note here")
            iconName: "notePlus"
            onTriggered: sidebar.createNote(rowMenu.path)
        }
        StyledMenuItem {
            visible: rowMenu.isFolder
            height: visible ? implicitHeight : 0
            text: qsTr("New text file here")
            iconName: "note"
            onTriggered: sidebar.createNote(rowMenu.path, "txt")
        }
        StyledMenuItem {
            visible: rowMenu.isFolder
            height: visible ? implicitHeight : 0
            text: qsTr("New folder here")
            iconName: "folderPlus"
            onTriggered: sidebar.createFolder(rowMenu.path)
        }
        StyledMenuItem {
            visible: !rowMenu.isFolder
            height: visible ? implicitHeight : 0
            text: qsTr("Open")
            iconName: "note"
            onTriggered: App.openNote(rowMenu.path)
        }
        StyledMenuItem {
            visible: !rowMenu.isFolder
            height: visible ? implicitHeight : 0
            text: rowMenu.pinned ? qsTr("Unpin") : qsTr("Pin to top")
            iconName: "pin"
            shortcutText: "Ctrl+Shift+P"
            onTriggered: App.togglePinned(rowMenu.path)
        }
        StyledMenuItem {
            visible: rowMenu.pinned && App.notes.pinnedCount > 1 && App.notes.rowOf(rowMenu.path) > 0
            height: visible ? implicitHeight : 0
            text: qsTr("Move up")
            shortcutText: "Alt+↑"
            onTriggered: sidebar.movePinnedBy(rowMenu.path, -1)
        }
        StyledMenuItem {
            visible: rowMenu.pinned && App.notes.pinnedCount > 1 && App.notes.rowOf(rowMenu.path) >= 0 && App.notes.rowOf(rowMenu.path) < App.notes.pinnedCount - 1
            height: visible ? implicitHeight : 0
            text: qsTr("Move down")
            shortcutText: "Alt+↓"
            onTriggered: sidebar.movePinnedBy(rowMenu.path, 1)
        }
        StyledMenuSeparator {}
        StyledMenuItem {
            text: qsTr("Rename")
            iconName: "pencil"
            shortcutText: "F2"
            onTriggered: sidebar.rename(rowMenu.path)
        }
        StyledMenuItem {
            text: qsTr("Show in file manager")
            iconName: "external"
            onTriggered: App.showInFileManager(rowMenu.path)
        }
        StyledMenuSeparator {}
        StyledMenuItem {
            visible: rowMenu.external
            height: visible ? implicitHeight : 0
            text: qsTr("Remove from list")
            iconName: "close"
            shortcutText: "Del"
            onTriggered: App.removeExternal(rowMenu.path)
        }
        StyledMenuItem {
            visible: !rowMenu.external
            height: visible ? implicitHeight : 0
            text: qsTr("Delete")
            iconName: "trash"
            shortcutText: "Del"
            danger: true
            onTriggered: sidebar.deleteRequested(rowMenu.path, rowMenu.name, rowMenu.isFolder)
        }
    }

    StyledMenu {
        id: emptyMenu
        StyledMenuItem {
            text: qsTr("New note")
            iconName: "notePlus"
            shortcutText: "Ctrl+N"
            onTriggered: sidebar.createNote("")
        }
        StyledMenuItem {
            text: qsTr("New text file")
            iconName: "note"
            shortcutText: "Ctrl+Alt+N"
            onTriggered: sidebar.createNote("", "txt")
        }
        StyledMenuItem {
            text: qsTr("New folder")
            iconName: "folderPlus"
            shortcutText: "Ctrl+Shift+N"
            onTriggered: sidebar.createFolder("")
        }
        StyledMenuItem {
            text: qsTr("Open file…")
            iconName: "import"
            shortcutText: "Ctrl+O"
            onTriggered: sidebar.importRequested()
        }
        StyledMenuSeparator {}
        StyledMenuItem {
            text: qsTr("Open notes folder")
            iconName: "external"
            onTriggered: App.showInFileManager("")
        }
        StyledMenuItem {
            text: qsTr("Refresh")
            onTriggered: App.refresh()
        }
    }
}
