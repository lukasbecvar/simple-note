import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import SimpleNote
import SimpleNote.Core

ApplicationWindow
{
    id: window
    readonly property bool maximized: visibility === Window.Maximized || visibility === Window.FullScreen
    property bool sidebarVisible: AppSettings.value("sidebarVisible", true) === true || AppSettings.value("sidebarVisible", true) === "true"
    property int sidebarWidth: AppSettings.sidebarWidth
    width: 1120
    height: 740
    minimumWidth: 560
    minimumHeight: 400
    visible: true
    title: App.hasCurrentNote ? App.currentNoteName + " — Simple Note" : "Simple Note"
    flags: Qt.Window | Qt.FramelessWindowHint
    color: Theme.background
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSize

    palette {
        window: Theme.sidebar
        windowText: Theme.text
        base: Theme.background
        alternateBase: Theme.surface
        text: Theme.text
        button: Theme.surface
        buttonText: Theme.text
        brightText: "#ffffff"
        highlight: Theme.accent
        highlightedText: "#1b1b1b"
        placeholderText: Theme.textMuted
        toolTipBase: Theme.surfaceRaised
        toolTipText: Theme.text
        light: "#3a3a3a"
        midlight: "#333333"
        mid: Theme.border
        dark: "#141414"
        shadow: "#000000"
        link: Theme.accent
    }

    Component.onCompleted: {
        const w = Number(AppSettings.value("windowWidth", 0))
        const h = Number(AppSettings.value("windowHeight", 0))
        if (w >= minimumWidth && h >= minimumHeight) {
            width = Math.min(w, Screen.desktopAvailableWidth)
            height = Math.min(h, Screen.desktopAvailableHeight)
        }
        if (Qt.platform.pluginName !== "wayland") {
            const x = Number(AppSettings.value("windowX", -1))
            const y = Number(AppSettings.value("windowY", -1))
            if (x >= 0 && y >= 0 && x < Screen.desktopAvailableWidth - 100 && y < Screen.desktopAvailableHeight - 100) {
                window.x = x
                window.y = y
            }
        }
        if (AppSettings.value("windowMaximized", false) === true || AppSettings.value("windowMaximized", false) === "true")
            showMaximized()
    }

    onClosing: {
        AppSettings.setValue("windowMaximized", maximized)
        if (!maximized) {
            AppSettings.setValue("windowWidth", width)
            AppSettings.setValue("windowHeight", height)
            AppSettings.setValue("windowX", x)
            AppSettings.setValue("windowY", y)
        }
        AppSettings.setValue("sidebarVisible", sidebarVisible)
        AppSettings.sidebarWidth = sidebarWidth
        App.shutdown()
    }

    function newNote(type) {
        if (!App.hasNotesDirectory)
            return
        sidebar.createNote("", type || "md")
    }

    function toggleSidebar() {
        sidebarVisible = !sidebarVisible
    }

    function confirmDelete(path, name, isFolder) {
        confirmDialog.path = path
        confirmDialog.title = isFolder ? qsTr("Delete folder “%1”?").arg(name) : qsTr("Delete “%1”?").arg(name)
        confirmDialog.message = isFolder
            ? qsTr("The folder and the notes in it will be moved to the trash.")
            : qsTr("The note will be moved to the trash.")
        confirmDialog.open()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: window.maximized ? 0 : 1
        spacing: 0

        TitleBar {
            Layout.fillWidth: true
            window: window
            sidebarVisible: window.sidebarVisible
            onToggleSidebar: window.toggleSidebar()
            onOpenSettings: settingsDialog.open()
        }

        WelcomeScreen {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !App.hasNotesDirectory
            onChooseFolder: folderDialog.open()
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: App.hasNotesDirectory

            Sidebar {
                id: sidebar
                x: window.sidebarVisible ? 0 : -width
                width: window.sidebarWidth
                height: parent.height
                visible: x > -width
                Behavior on x { NumberAnimation { duration: Theme.normal; easing.type: Easing.OutCubic } }
                onNoteCreated: editorPane.focusTitle()
                onDeleteRequested: (path, name, isFolder) => window.confirmDelete(path, name, isFolder)
                onImportRequested: importDialog.open()
            }

            Rectangle {
                id: splitter
                x: sidebar.x + sidebar.width
                width: 1
                height: parent.height
                color: splitterMouse.containsMouse || splitterMouse.pressed ? Theme.accent : Theme.border
                visible: window.sidebarVisible
                Behavior on color { ColorAnimation { duration: Theme.fast } }
                MouseArea {
                    id: splitterMouse
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 7
                    height: parent.height
                    hoverEnabled: true
                    cursorShape: Qt.SplitHCursor
                    preventStealing: true
                    property real startX
                    property int startWidth
                    onPressed: (event) => {
                        startX = mapToItem(null, event.x, 0).x
                        startWidth = window.sidebarWidth
                    }
                    onPositionChanged: (event) => {
                        if (!pressed)
                            return
                        const dx = mapToItem(null, event.x, 0).x - startX
                        window.sidebarWidth = Math.max(180, Math.min(520, startWidth + dx))
                    }
                    onReleased: AppSettings.sidebarWidth = window.sidebarWidth
                    onDoubleClicked: {
                        window.sidebarWidth = 260
                        AppSettings.sidebarWidth = 260
                    }
                }
            }

            EditorPane {
                id: editorPane
                x: window.sidebarVisible ? sidebar.width + 1 : 0
                width: parent.width - x
                height: parent.height
                onNewNoteRequested: window.newNote()
            }

            DropArea {
                id: fileDrop
                anchors.fill: parent
                keys: ["text/uri-list"]
                onEntered: (drag) => drag.accept(Qt.CopyAction)
                onDropped: (drop) => {
                    for (const url of drop.urls)
                        App.importNote(url.toString())
                    drop.accept(Qt.CopyAction)
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 8
                    visible: fileDrop.containsDrag
                    color: Qt.rgba(0, 0, 0, 0.35)
                    radius: Theme.radius
                    border.color: Theme.accent
                    border.width: 2
                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Drop Markdown or text files to open them")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSize + 2
                    }
                }
            }
        }

        StatusBar {
            Layout.fillWidth: true
            visible: App.hasNotesDirectory
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: "#3a3a3a"
        border.width: window.maximized ? 0 : 1
        z: 1000
    }

    ResizeHandles {
        window: window
        visible: !window.maximized
        z: 1001
    }

    Toast {
        id: toast
        z: 1002
    }

    Connections {
        target: App
        function onErrorOccurred(message) { toast.show(message) }
    }

    FolderDialog {
        id: folderDialog
        objectName: "folderDialog"
        title: qsTr("Choose a folder for your notes")
        currentFolder: App.hasNotesDirectory ? "file:///" + App.notesDirectory.replace(/^\//, "") : ""
        onAccepted: App.chooseNotesDirectory(selectedFolder.toString())
    }

    FileDialog {
        id: importDialog
        objectName: "importDialog"
        title: qsTr("Open Markdown or text files")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Notes (*.md *.MD *.Md *.txt *.TXT)"), qsTr("All files (*)")]
        onAccepted: {
            for (const url of selectedFiles)
                App.importNote(url.toString())
        }
    }

    SettingsDialog {
        id: settingsDialog
        objectName: "settingsDialog"
        onChangeFolder: {
            close()
            folderDialog.open()
        }
    }

    ConfirmDialog {
        id: confirmDialog
        property string path
        onConfirmed: App.remove(path)
    }

    Shortcut { sequences: [StandardKey.New]; onActivated: window.newNote() }
    Shortcut {
        sequence: "Ctrl+Alt+N"
        enabled: App.hasNotesDirectory
        onActivated: window.newNote("txt")
    }
    Shortcut {
        sequence: "Ctrl+Shift+N"
        enabled: App.hasNotesDirectory
        onActivated: sidebar.createFolder("")
    }
    Shortcut {
        sequences: [StandardKey.Find, "Ctrl+P"]
        enabled: App.hasNotesDirectory
        onActivated: {
            window.sidebarVisible = true
            sidebar.focusSearch()
        }
    }
    Shortcut { sequence: "Ctrl+,"; enabled: App.hasNotesDirectory; onActivated: settingsDialog.open() }
    Shortcut { sequence: "Ctrl+\\"; enabled: App.hasNotesDirectory; onActivated: window.toggleSidebar() }
    Shortcut { sequences: [StandardKey.Save]; onActivated: App.saveNow() }
    Shortcut { sequences: [StandardKey.Open]; enabled: App.hasNotesDirectory; onActivated: importDialog.open() }
    Shortcut {
        sequence: "Ctrl+Shift+P"
        enabled: App.hasCurrentNote
        onActivated: App.togglePinned(App.currentNotePath)
    }
    Shortcut { sequence: "F2"; enabled: App.hasCurrentNote; onActivated: editorPane.focusTitle() }
    Shortcut { sequences: [StandardKey.Quit]; onActivated: window.close() }
    Shortcut { sequence: "Ctrl+0"; enabled: App.hasCurrentNote; onActivated: Editor.setHeading(0) }
    Shortcut { sequence: "Ctrl+1"; enabled: App.hasCurrentNote; onActivated: Editor.setHeading(1) }
    Shortcut { sequence: "Ctrl+2"; enabled: App.hasCurrentNote; onActivated: Editor.setHeading(2) }
    Shortcut { sequence: "Ctrl+3"; enabled: App.hasCurrentNote; onActivated: Editor.setHeading(3) }
    Shortcut { sequence: "Ctrl+4"; enabled: App.hasCurrentNote; onActivated: Editor.setHeading(4) }
    Shortcut { sequence: "Ctrl+5"; enabled: App.hasCurrentNote; onActivated: Editor.setHeading(5) }
    Shortcut { sequence: "Ctrl+6"; enabled: App.hasCurrentNote; onActivated: Editor.setHeading(6) }
    Shortcut {
        sequences: ["Ctrl+Shift+7", "Ctrl+&"]
        enabled: App.hasCurrentNote
        onActivated: Editor.toggleList(Editor.NumberedList)
    }
    Shortcut {
        sequences: ["Ctrl+Shift+8", "Ctrl+*"]
        enabled: App.hasCurrentNote
        onActivated: Editor.toggleList(Editor.BulletList)
    }
    Shortcut {
        sequences: ["Ctrl+Shift+9", "Ctrl+("]
        enabled: App.hasCurrentNote
        onActivated: Editor.toggleList(Editor.CheckList)
    }
}
