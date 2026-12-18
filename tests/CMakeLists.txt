include(Catch)

add_executable(simplenote_tests
    test_main.cpp
    test_markdown_parser.cpp
    test_markdown_serializer.cpp
    test_note_manager.cpp
    test_filesystem.cpp
    test_editor.cpp
    test_app_controller.cpp)
target_link_libraries(simplenote_tests PRIVATE simplenote_core Catch2::Catch2)
simplenote_set_warnings(simplenote_tests)

catch_discover_tests(simplenote_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" DISCOVERY_MODE PRE_TEST)
if(SIMPLENOTE_BUILD_APP)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(simplenote_ui_tests test_main.cpp test_ui.cpp)
    target_link_libraries(simplenote_ui_tests PRIVATE simplenote_app Qt6::Test Catch2::Catch2)
    target_compile_definitions(simplenote_ui_tests PRIVATE ENABLE_UI_TESTS)
    simplenote_set_warnings(simplenote_ui_tests)
    catch_discover_tests(simplenote_ui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" DISCOVERY_MODE PRE_TEST)
endif()
