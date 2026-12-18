# third-party dependencies, fetched at configure time and linked statically so the application has no runtime dependencies besides qt
include(FetchContent)
set(SIMPLENOTE_CMARK_GFM_VERSION "0.29.0.gfm.13" CACHE STRING "cmark-gfm release to build")
set(CMARK_TESTS OFF CACHE BOOL "" FORCE)
set(CMARK_SHARED OFF CACHE BOOL "" FORCE)
set(CMARK_STATIC ON CACHE BOOL "" FORCE)
set(CMARK_LIB_FUZZER OFF CACHE BOOL "" FORCE)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_Declare(cmark_gfm URL "https://github.com/github/cmark-gfm/archive/refs/tags/${SIMPLENOTE_CMARK_GFM_VERSION}.tar.gz" DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(cmark_gfm)
unset(CMAKE_POLICY_VERSION_MINIMUM)

add_library(simplenote_cmark INTERFACE)
target_link_libraries(simplenote_cmark INTERFACE libcmark-gfm-extensions_static libcmark-gfm_static)
target_include_directories(simplenote_cmark SYSTEM INTERFACE
    "${cmark_gfm_SOURCE_DIR}/src"
    "${cmark_gfm_SOURCE_DIR}/extensions"
    "${cmark_gfm_BINARY_DIR}/src"
    "${cmark_gfm_BINARY_DIR}/extensions")
target_compile_definitions(simplenote_cmark INTERFACE CMARK_GFM_STATIC_DEFINE CMARK_GFM_EXTENSIONS_STATIC_DEFINE)

# catch2 (tests only)
if(SIMPLENOTE_BUILD_TESTS)
    find_package(Catch2 3 QUIET)
    if(NOT Catch2_FOUND)
        FetchContent_Declare(Catch2 URL "https://github.com/catchorg/Catch2/archive/refs/tags/v3.7.1.tar.gz" DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
        FetchContent_MakeAvailable(Catch2)
        list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
    endif()
endif()
