cmake_minimum_required(VERSION 3.25)
project(WinCust LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT: the engine must run on a clean Windows without a redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(wincust_build INTERFACE)
target_compile_options(wincust_build INTERFACE /W4 /WX /permissive- /utf-8 /guard:cf)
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
  engine/core/pcinfo.cpp
  engine/core/placement.cpp
  engine/core/registry.cpp
  engine/core/settings.cpp
  engine/core/snapshot.cpp
  engine/core/text.cpp)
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
  engine/app/widgets/widget_manager.cpp
  engine/app/widgets/widget_window.cpp
  engine/app/engine.manifest)
set(ENGINE_LIBRARIES wincust_pipe shell32 ole32 d2d1 dwrite wtsapi32)

add_executable(WinCustEngine WIN32 ${ENGINE_SOURCES})
target_link_libraries(WinCustEngine PRIVATE ${ENGINE_LIBRARIES})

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
  engine/tests/installed_apps_test.cpp
  engine/tests/pipe_test.cpp
  engine/tests/placement_test.cpp
  engine/tests/protocol_test.cpp
  engine/tests/settings_test.cpp
  engine/tests/snapshot_test.cpp)
target_link_libraries(wincust_tests PRIVATE wincust_pipe)
target_compile_definitions(wincust_tests PRIVATE
  CRASH_CHILD_PATH=L"$<TARGET_FILE:crash_child>"
  ENGINE_TEST_HOST_PATH=L"$<TARGET_FILE:engine_test_host>")
add_dependencies(wincust_tests crash_child engine_test_host)
add_test(NAME wincust_tests COMMAND wincust_tests)
set_tests_properties(wincust_tests PROPERTIES TIMEOUT 180)
