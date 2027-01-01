cmake_minimum_required(VERSION 3.20)
set(board_version "1.2.2")
if(NOT "$ENV{DESKTOP_TODO_VERSION}" STREQUAL "")
    set(board_version "$ENV{DESKTOP_TODO_VERSION}")
endif()
if(NOT board_version MATCHES "^[0-9]+[.][0-9]+[.][0-9]+$")
    message(FATAL_ERROR "DESKTOP_TODO_VERSION must be a numeric major.minor.patch version")
endif()
project(DesktopTodoBoard VERSION ${board_version} LANGUAGES CXX)
foreach(component MAJOR MINOR PATCH)
    if(PROJECT_VERSION_${component} GREATER 65535)
        message(FATAL_ERROR "Windows version components must fit into a WORD")
    endif()
endforeach()
configure_file(src/board_version.h.in board_version.h @ONLY)
if(NOT WIN32)
    message(FATAL_ERROR "DesktopTodoBoard targets Windows only.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
set(AUTOUPDATER_RENDER_HTML OFF CACHE BOOL "Use plain release notes")
FetchContent_Declare(autoupdater
    URL https://codeload.github.com/CandyTek/github-releases-autoupdater/zip/f51ee7b5567b3fd9d739058336ddda35a1063abd
    URL_HASH SHA256=0642e6b89af304dc9aca56fc0198821046b9054b72349c2eaa1f348acbef4ca6
)
FetchContent_MakeAvailable(autoupdater)
FetchContent_Declare(board_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/include.zip
    URL_HASH SHA256=b8cb0ef2dd7f57f18933997c9934bb1fa962594f701cd5a8d3c2c80541559372
)
FetchContent_MakeAvailable(board_json)
configure_file("${board_json_SOURCE_DIR}/LICENSE.MIT" LICENSE-json COPYONLY)
configure_file("${autoupdater_SOURCE_DIR}/LICENSE" LICENSE-Autoupdater COPYONLY)
add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
if(MSVC)
    add_compile_options(/utf-8 /W4 /permissive- /EHsc)
endif()

add_library(board STATIC src/store.cpp src/sync.cpp src/dav.cpp src/panel.cpp src/preferences.cpp src/docking.cpp src/updates.cpp)
target_link_libraries(board PUBLIC user32 gdi32 gdiplus shell32 ole32 comctl32 winhttp crypt32 autoupdater::autoupdater)
target_include_directories(board SYSTEM PRIVATE "${board_json_SOURCE_DIR}/include")
target_include_directories(board PUBLIC src "${CMAKE_CURRENT_BINARY_DIR}")
add_executable(DesktopTodoBoard WIN32 src/main.cpp src/dialogs.cpp src/app.rc)
target_include_directories(DesktopTodoBoard PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
set_property(SOURCE src/app.rc APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/board.ico"
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE;${CMAKE_CURRENT_SOURCE_DIR}/LICENSE-DeskNote;${CMAKE_CURRENT_BINARY_DIR}/LICENSE-Autoupdater;${CMAKE_CURRENT_BINARY_DIR}/LICENSE-json;${CMAKE_CURRENT_BINARY_DIR}/board_version.h")
target_link_libraries(DesktopTodoBoard PRIVATE board comdlg32 imm32 shcore)
include(CTest)
if(BUILD_TESTING)
    add_executable(BoardTests tests/tests.cpp)
    target_link_libraries(BoardTests PRIVATE board)
    add_test(NAME BoardTests COMMAND BoardTests)
    add_executable(SyncTests tests/sync_tests.cpp)
    target_link_libraries(SyncTests PRIVATE board)
    add_test(NAME SyncTests COMMAND SyncTests)
endif()
install(TARGETS DesktopTodoBoard RUNTIME DESTINATION .)
install(FILES LICENSE LICENSE-DeskNote "${CMAKE_CURRENT_BINARY_DIR}/LICENSE-Autoupdater" "${CMAKE_CURRENT_BINARY_DIR}/LICENSE-json"
    README.md README_zh.md preview.png DESTINATION .)
install(FILES docs/guide.md docs/guide_zh.md docs/sync.md
    docs/app-icon.png docs/download-windows.svg docs/download-android.svg
    docs/board-en.png docs/board-zh.png docs/windows-en.png
    docs/android.png docs/android-en.png docs/widgets.png docs/widgets-en.png DESTINATION docs)
