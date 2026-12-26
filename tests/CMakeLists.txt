include(Catch)

add_executable(simplenote_tests
    test_main.cpp
    test_markdown_parser.cpp
    test_markdown_serializer.cpp
    test_note_manager.cpp
    test_filesystem.cpp
    test_editor.cpp
    test_app_controller.cpp
    test_settings.cpp)
target_link_libraries(simplenote_tests PRIVATE simplenote_core Catch2::Catch2)
simplenote_set_warnings(simplenote_tests)

catch_discover_tests(simplenote_tests DISCOVERY_MODE PRE_TEST)

if(SIMPLENOTE_BUILD_APP)
    add_executable(simplenote_ui_tests test_main.cpp test_ui.cpp)
    target_link_libraries(simplenote_ui_tests PRIVATE simplenote_ui Catch2::Catch2)
    simplenote_set_warnings(simplenote_ui_tests)
    catch_discover_tests(simplenote_ui_tests DISCOVERY_MODE PRE_TEST)
endif()
