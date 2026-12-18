pragma Singleton
import QtQuick

QtObject {
    readonly property color background: "#181818"
    readonly property color sidebar: "#202020"
    readonly property color editor: "#181818"
    readonly property color surface: "#282828"
    readonly property color surfaceRaised: "#2c2c2c"
    readonly property color text: "#E5E5E5"
    readonly property color textSecondary: "#999999"
    readonly property color textMuted: "#6b6b6b"
    readonly property color accent: "#D6A85C"
    readonly property color accentSoft: Qt.rgba(0.839, 0.659, 0.361, 0.14)
    readonly property color border: "#303030"
    readonly property color hover: Qt.rgba(1, 1, 1, 0.045)
    readonly property color pressed: Qt.rgba(1, 1, 1, 0.08)
    readonly property color selection: Qt.rgba(0.839, 0.659, 0.361, 0.30)
    readonly property color danger: "#E5735F"
    readonly property color dangerStrong: "#C4483A"
    readonly property color codeBackground: "#262626"
    readonly property color quoteBar: "#4a4136"
    readonly property string fontFamily: Qt.application.font.family
    readonly property int fontSize: 13
    readonly property int fontSizeSmall: 12
    readonly property int fontSizeTitle: 26
    readonly property int editorFontSize: 15
    readonly property int titleBarHeight: 38
    readonly property int statusBarHeight: 26
    readonly property int radius: 6
    readonly property int radiusSmall: 4
    readonly property int rowHeight: 28
    readonly property int editorMaxWidth: 1140
    readonly property int fast: 90
    readonly property int normal: 150
}
