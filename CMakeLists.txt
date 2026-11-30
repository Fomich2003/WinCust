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

add_library(wincust_core STATIC
  engine/core/apply.cpp
  engine/core/atomic_file.cpp
  engine/core/config.cpp
  engine/core/engine_service.cpp
  engine/core/registry.cpp
  engine/core/settings.cpp
  engine/core/snapshot.cpp)
target_include_directories(wincust_core PUBLIC engine/core)
target_include_directories(wincust_core SYSTEM PUBLIC third_party)
target_link_libraries(wincust_core PUBLIC wincust_build)

add_library(wincust_pipe STATIC engine/app/pipe_server.cpp)
target_include_directories(wincust_pipe PUBLIC engine/app)
target_link_libraries(wincust_pipe PUBLIC wincust_core)

add_executable(WinCustEngine WIN32 engine/app/main.cpp engine/app/autostart.cpp engine/app/engine.manifest)
target_link_libraries(WinCustEngine PRIVATE wincust_pipe shell32 ole32)

enable_testing()

add_executable(crash_child engine/tests/crash_child.cpp)
target_link_libraries(crash_child PRIVATE wincust_core)

add_executable(engine_test_host WIN32 engine/app/main.cpp engine/app/autostart.cpp engine/app/engine.manifest)
target_compile_definitions(engine_test_host PRIVATE WINCUST_TEST_HOST)
target_link_libraries(engine_test_host PRIVATE wincust_pipe shell32 ole32)

add_executable(wincust_tests
  engine/tests/main.cpp
  engine/tests/apply_test.cpp
  engine/tests/pipe_test.cpp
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
