cmake_minimum_required(VERSION 3.25)
project(WinCust LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT: the engine must run on a clean Windows without a redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(wincust_build INTERFACE)
target_compile_options(wincust_build INTERFACE $<$<COMPILE_LANGUAGE:CXX>:/W4 /WX /permissive- /utf-8 /guard:cf>)
target_compile_definitions(wincust_build INTERFACE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

# The BIOS rules are built into the engine, so nobody can swap the file on disk.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS rules/bios.json)
file(READ rules/bios.json BIOS_RULES_TEXT)
configure_file(engine/core/bios_rules.h.in generated/bios_rules.h @ONLY)

add_library(wincust_core STATIC
  engine/core/accounts.cpp
  engine/core/advisor.cpp
  engine/core/apply.cpp
  engine/core/atomic_file.cpp
  engine/core/config.cpp
  engine/core/engine_service.cpp
  engine/core/installed_apps.cpp
  engine/core/metrics.cpp
  engine/core/music.cpp
  engine/core/restore_point_command.cpp
  engine/core/pcinfo.cpp
  engine/core/placement.cpp
  engine/core/profiles.cpp
  engine/core/registry.cpp
  engine/core/settings.cpp
  engine/core/snapshot.cpp
  engine/core/text.cpp
  engine/core/wallpaper_apps.cpp
  engine/core/widget_content.cpp)
target_include_directories(wincust_core PUBLIC engine/core ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_include_directories(wincust_core SYSTEM PUBLIC third_party)
target_link_libraries(wincust_core PUBLIC wincust_build netapi32)

add_library(wincust_pipe STATIC engine/app/pipe_server.cpp)
target_include_directories(wincust_pipe PUBLIC engine/app)
target_link_libraries(wincust_pipe PUBLIC wincust_core)

set(ENGINE_SOURCES
  engine/app/main.cpp
  engine/app/autostart.cpp
  engine/app/system_actions.cpp
  engine/app/windows_settings.cpp
  engine/app/desktop_image.cpp
  engine/app/net.cpp
  engine/app/restore_point.cpp
  engine/app/widgets/music_reader.cpp
  engine/app/widgets/widget_manager.cpp
  engine/app/widgets/widget_window.cpp
  engine/app/wincust.rc
  engine/app/engine.manifest)
set(ENGINE_LIBRARIES wincust_pipe shell32 ole32 d2d1 dwrite wtsapi32 iphlpapi powrprof windowsapp winhttp windowscodecs)
# The Windows Runtime headers are not warning-free.
set_source_files_properties(engine/app/widgets/music_reader.cpp engine/app/system_actions.cpp PROPERTIES COMPILE_OPTIONS "/external:anglebrackets;/external:W0")

add_executable(WinCustEngine WIN32 ${ENGINE_SOURCES})
target_link_libraries(WinCustEngine PRIVATE ${ENGINE_LIBRARIES})

# Official WebView2 SDK, pinned by version and hash.
include(FetchContent)
FetchContent_Declare(webview2
  URL https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.4370.26/microsoft.web.webview2.1.0.4370.26.nupkg
  URL_HASH SHA256=1c0dacac84b70109b3fd42f90c53a0ba942abc3a87590d7a4e0ccd86e4a06cf4
  DOWNLOAD_NAME webview2.zip
  DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
FetchContent_MakeAvailable(webview2)

add_library(wincust_client STATIC shell/engine_client.cpp)
target_include_directories(wincust_client PUBLIC shell)
target_link_libraries(wincust_client PUBLIC wincust_pipe)

add_executable(WinCust WIN32 shell/main.cpp engine/app/wincust.rc engine/app/engine.manifest)
target_include_directories(WinCust SYSTEM PRIVATE ${webview2_SOURCE_DIR}/build/native/include)
target_link_libraries(WinCust PRIVATE wincust_client wincust_pipe shell32 ole32 version
  ${webview2_SOURCE_DIR}/build/native/x64/WebView2LoaderStatic.lib)

enable_testing()

add_executable(crash_child engine/tests/crash_child.cpp)
target_link_libraries(crash_child PRIVATE wincust_core)

add_executable(engine_test_host WIN32 ${ENGINE_SOURCES})
target_compile_definitions(engine_test_host PRIVATE WINCUST_TEST_HOST)
target_link_libraries(engine_test_host PRIVATE ${ENGINE_LIBRARIES})

add_executable(wincust_tests
  engine/tests/main.cpp
  engine/tests/advisor_test.cpp
  engine/tests/apply_test.cpp
  engine/tests/engine_client_test.cpp
  engine/tests/installed_apps_test.cpp
  engine/tests/metrics_test.cpp
  engine/tests/music_test.cpp
  engine/tests/personal_test.cpp
  engine/tests/pipe_test.cpp
  engine/tests/placement_test.cpp
  engine/tests/profile_test.cpp
  engine/tests/protocol_test.cpp
  engine/tests/settings_test.cpp
  engine/tests/snapshot_test.cpp
  engine/tests/wallpaper_apps_test.cpp
  engine/tests/wallpaper_test.cpp
  engine/tests/restore_point_test.cpp
  engine/tests/widget_content_test.cpp)
target_link_libraries(wincust_tests PRIVATE wincust_pipe wincust_client)
target_compile_definitions(wincust_tests PRIVATE
  CRASH_CHILD_PATH=L"$<TARGET_FILE:crash_child>"
  ENGINE_TEST_HOST_PATH=L"$<TARGET_FILE:engine_test_host>")
add_dependencies(wincust_tests crash_child engine_test_host)
add_test(NAME wincust_tests COMMAND wincust_tests)
set_tests_properties(wincust_tests PROPERTIES TIMEOUT 180)
