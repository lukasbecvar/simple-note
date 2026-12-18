cmake_minimum_required(VERSION 3.21)
set(SIMPLENOTE_VERSION "1.0.0" CACHE STRING "Application version (X.Y.Z)")

project(SimpleNote
    VERSION ${SIMPLENOTE_VERSION}
    DESCRIPTION "Minimalist Markdown notes"
    HOMEPAGE_URL "https://github.com/lukasbecvar/simple-note"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SIMPLENOTE_BUILD_APP "Build the desktop application" ON)
option(SIMPLENOTE_BUILD_TESTS "Build the unit tests" ON)
option(SIMPLENOTE_WERROR "Treat compiler warnings as errors" OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(GNUInstallDirs)
include(cmake/CompilerWarnings.cmake)
include(cmake/Dependencies.cmake)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.8)

add_subdirectory(src)

if(SIMPLENOTE_BUILD_APP)
    add_subdirectory(ui)
endif()

if(SIMPLENOTE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(SIMPLENOTE_BUILD_APP AND UNIX AND NOT APPLE)
    include(cmake/Packaging.cmake)
endif()
