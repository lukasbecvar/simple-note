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

# application logic (Qt, but no QML)
add_library(simplenote_core STATIC
    core/AppController.cpp
    core/AppController.h
    editor/EditorController.cpp
    editor/EditorController.h
    editor/TextDocumentBridge.cpp
    editor/TextDocumentBridge.h
    filesystem/FileWatcher.cpp
    filesystem/FileWatcher.h
    notes/NoteTreeModel.cpp
    notes/NoteTreeModel.h
    settings/Settings.cpp
    settings/Settings.h)
target_include_directories(simplenote_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(simplenote_core PUBLIC simplenote_markdown simplenote_notes Qt6::Core Qt6::Gui Qt6::Quick)
target_compile_definitions(simplenote_core PUBLIC SIMPLENOTE_VERSION="${PROJECT_VERSION}")
simplenote_set_warnings(simplenote_core)

# desktop application
if(SIMPLENOTE_BUILD_APP)
    find_package(Qt6 REQUIRED COMPONENTS Qml QuickControls2)
    add_library(simplenote_app STATIC core/Application.cpp core/Application.h)
    target_link_libraries(simplenote_app PUBLIC simplenote_core simplenote_uiplugin Qt6::Qml Qt6::Quick Qt6::QuickControls2)
    simplenote_set_warnings(simplenote_app)
    qt_add_executable(simple-note WIN32 main.cpp)
    set_target_properties(simple-note PROPERTIES OUTPUT_NAME "simple-note")
    target_link_libraries(simple-note PRIVATE simplenote_app)
    simplenote_set_warnings(simple-note)
    qt_add_resources(simple-note "app_resources" PREFIX "/" BASE "${PROJECT_SOURCE_DIR}/resources" FILES "${PROJECT_SOURCE_DIR}/resources/icons/simple-note.png")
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
