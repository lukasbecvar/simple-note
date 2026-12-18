# the QML user interface, built as a static QML module linked into the app
qt_policy(SET QTP0004 NEW)
qt_add_library(simplenote_ui STATIC)
set_source_files_properties(theme/Theme.qml theme/Icons.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(simplenote_ui
    URI SimpleNote
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/SimpleNote"
    QML_FILES
        Main.qml
        theme/Theme.qml
        theme/Icons.qml
        components/AppButton.qml
        components/AppScrollBar.qml
        components/AppTextField.qml
        components/AppToolTip.qml
        components/Icon.qml
        components/IconButton.qml
        components/NoteRow.qml
        components/PopupShadow.qml
        components/ResizeHandles.qml
        components/Sidebar.qml
        components/StatusBar.qml
        components/StyledMenu.qml
        components/StyledMenuItem.qml
        components/StyledMenuSeparator.qml
        components/TitleBar.qml
        components/Toast.qml
        components/WheelScroller.qml
        components/WindowButton.qml
        dialogs/AppDialog.qml
        dialogs/ConfirmDialog.qml
        dialogs/SettingsDialog.qml
        dialogs/WelcomeScreen.qml
        editor/EditorPane.qml
        editor/ExternalChangeBanner.qml
        editor/FormatToolbar.qml
        editor/LinkPopup.qml
        editor/MarkdownEditor.qml)

target_link_libraries(simplenote_ui PRIVATE Qt6::Quick Qt6::QuickControls2)
