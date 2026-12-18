import QtQuick
import QtQuick.Layouts
import SimpleNote
import SimpleNote.Core

Item {
    id: toolbar
    signal linkRequested(Item button)
    signal acted()
    implicitHeight: 34
    implicitWidth: row.implicitWidth

    component Divider: Rectangle {
        width: 1
        height: 16
        color: Theme.border
        Layout.leftMargin: 5
        Layout.rightMargin: 5
    }

    RowLayout {
        id: row
        anchors.verticalCenter: parent.verticalCenter
        spacing: 1

        IconButton {
            label: "B"; labelBold: true
            tooltip: qsTr("Bold") + "  (Ctrl+B)"
            active: Editor.bold
            onClicked: { Editor.toggleStyle(Editor.Bold); toolbar.acted() }
        }
        IconButton {
            label: "I"; labelItalic: true
            tooltip: qsTr("Italic") + "  (Ctrl+I)"
            active: Editor.italic
            onClicked: { Editor.toggleStyle(Editor.Italic); toolbar.acted() }
        }
        IconButton {
            label: "U"; labelUnderline: true
            tooltip: qsTr("Underline") + "  (Ctrl+U)"
            active: Editor.underline
            onClicked: { Editor.toggleStyle(Editor.Underline); toolbar.acted() }
        }
        IconButton {
            label: "S"; labelStrike: true
            tooltip: qsTr("Strikethrough") + "  (Ctrl+Shift+X)"
            active: Editor.strikethrough
            onClicked: { Editor.toggleStyle(Editor.Strikethrough); toolbar.acted() }
        }
        IconButton {
            iconName: "code"
            tooltip: qsTr("Inline code") + "  (Ctrl+E)"
            active: Editor.inlineCode
            onClicked: { Editor.toggleStyle(Editor.Code); toolbar.acted() }
        }

        Divider {}

        Repeater {
            model: 3
            IconButton {
                required property int index
                label: "H" + (index + 1)
                tooltip: qsTr("Heading %1").arg(index + 1) + "  (Ctrl+%1)".arg(index + 1)
                active: Editor.headingLevel === index + 1
                onClicked: { Editor.setHeading(index + 1); toolbar.acted() }
            }
        }

        Divider {}

        IconButton {
            iconName: "listBullet"
            tooltip: qsTr("Bulleted list") + "  (Ctrl+Shift+8)"
            active: Editor.listKind === Editor.BulletList
            onClicked: { Editor.toggleList(Editor.BulletList); toolbar.acted() }
        }
        IconButton {
            iconName: "listNumber"
            tooltip: qsTr("Numbered list") + "  (Ctrl+Shift+7)"
            active: Editor.listKind === Editor.NumberedList
            onClicked: { Editor.toggleList(Editor.NumberedList); toolbar.acted() }
        }
        IconButton {
            iconName: "checklist"
            tooltip: qsTr("Checklist") + "  (Ctrl+Shift+9)"
            active: Editor.listKind === Editor.CheckList
            onClicked: { Editor.toggleList(Editor.CheckList); toolbar.acted() }
        }

        Divider {}

        IconButton {
            iconName: "quote"
            tooltip: qsTr("Quote") + "  (Ctrl+Shift+Q)"
            active: Editor.quote
            onClicked: { Editor.toggleQuote(); toolbar.acted() }
        }
        IconButton {
            iconName: "codeBlock"
            tooltip: qsTr("Code block") + "  (Ctrl+Shift+C)"
            active: Editor.codeBlock
            onClicked: { Editor.toggleCodeBlock(); toolbar.acted() }
        }
        IconButton {
            id: linkButton
            iconName: "link"
            tooltip: qsTr("Link") + "  (Ctrl+K)"
            active: Editor.link.length > 0
            onClicked: toolbar.linkRequested(linkButton)
        }
        IconButton {
            iconName: "rule"
            tooltip: qsTr("Separator")
            onClicked: { Editor.insertRule(); toolbar.acted() }
        }
    }
}
