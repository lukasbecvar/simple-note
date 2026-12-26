# markdown: pure C++20 + cmark-gfm
add_library(simplenote_markdown STATIC
    markdown/MarkdownDocument.h
    markdown/MarkdownParser.cpp
    markdown/MarkdownParser.h
    markdown/MarkdownSerializer.cpp
    markdown/MarkdownSerializer.h)
target_include_directories(simplenote_markdown PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(simplenote_markdown PRIVATE simplenote_cmark)
simplenote_set_warnings(simplenote_markdown)

# notes storage: pure C++20 (std::filesystem)
add_library(simplenote_notes STATIC
    notes/NoteFile.cpp
    notes/NoteFile.h
    notes/NoteManager.cpp
    notes/NoteManager.h)
target_include_directories(simplenote_notes PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
simplenote_set_warnings(simplenote_notes)

# application logic without any user interface
find_package(Threads REQUIRED)
add_library(simplenote_core STATIC
    base/EventLoop.cpp
    base/EventLoop.h
    base/Log.cpp
    base/Log.h
    base/Signal.h
    base/Text.cpp
    base/Text.h
    core/AppController.cpp
    core/AppController.h
    editor/EditorController.cpp
    editor/EditorController.h
    editor/Html.cpp
    editor/Html.h
    editor/TextDocument.cpp
    editor/TextDocument.h
    filesystem/FileWatcher.cpp
    filesystem/FileWatcher.h
    notes/NoteTreeModel.cpp
    notes/NoteTreeModel.h
    platform/Paths.cpp
    platform/Paths.h
    platform/Trash.cpp
    platform/Trash.h
    settings/IniFile.cpp
    settings/IniFile.h
    settings/Settings.cpp
    settings/Settings.h)
target_include_directories(simplenote_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(simplenote_core PUBLIC simplenote_markdown simplenote_notes simplenote_harfbuzz Threads::Threads)
target_compile_definitions(simplenote_core PUBLIC SIMPLENOTE_VERSION="${PROJECT_VERSION}")
simplenote_set_warnings(simplenote_core)

# software renderer and text shaping
add_library(simplenote_graphics STATIC
    graphics/Canvas.cpp
    graphics/Canvas.h
    graphics/Font.cpp
    graphics/Font.h
    graphics/Geometry.h
    graphics/Icons.cpp
    graphics/Icons.h
    graphics/TextLayout.cpp
    graphics/TextLayout.h)
target_link_libraries(simplenote_graphics PUBLIC simplenote_core simplenote_fonts)
simplenote_set_warnings(simplenote_graphics)

# widgets and windows, independent of the windowing system
add_library(simplenote_ui STATIC
    ui/Controls.cpp
    ui/Controls.h
    ui/Dialogs.cpp
    ui/Dialogs.h
    ui/EditorPane.cpp
    ui/EditorPane.h
    ui/HeadlessHost.h
    ui/MainWindow.cpp
    ui/MainWindow.h
    ui/Popup.cpp
    ui/Popup.h
    ui/Sidebar.cpp
    ui/Sidebar.h
    ui/TextView.cpp
    ui/TextView.h
    ui/Theme.h
    ui/Widget.cpp
    ui/Widget.h
    ui/Window.cpp
    ui/Window.h)
target_link_libraries(simplenote_ui PUBLIC simplenote_graphics)
simplenote_set_warnings(simplenote_ui)

# desktop application
if(SIMPLENOTE_BUILD_APP)
    add_executable(simple-note WIN32 main.cpp core/Application.cpp core/Application.h platform/SdlHost.cpp platform/SdlHost.h)
    target_link_libraries(simple-note PRIVATE simplenote_ui SDL3::SDL3)
    simplenote_set_warnings(simple-note)
    if(WIN32)
        target_sources(simple-note PRIVATE "${PROJECT_SOURCE_DIR}/packaging/windows/simple-note.rc")
    endif()
    install(TARGETS simple-note BUNDLE DESTINATION . COMPONENT app RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT app)
    if(UNIX AND NOT APPLE)
        install(FILES "${PROJECT_SOURCE_DIR}/packaging/linux/simple-note.desktop" DESTINATION ${CMAKE_INSTALL_DATADIR}/applications COMPONENT app)
        install(FILES "${PROJECT_SOURCE_DIR}/resources/icons/simple-note.svg" DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps COMPONENT app)
        install(FILES "${PROJECT_SOURCE_DIR}/resources/icons/simple-note.png" DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps COMPONENT app)
    endif()
endif()
