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
  engine/core/atomic_file.cpp
  engine/core/registry.cpp
  engine/core/settings.cpp
  engine/core/snapshot.cpp)
target_include_directories(wincust_core PUBLIC engine/core)
target_include_directories(wincust_core SYSTEM PUBLIC third_party)
target_link_libraries(wincust_core PUBLIC wincust_build)

enable_testing()
add_executable(wincust_tests
  engine/tests/main.cpp
  engine/tests/settings_test.cpp
  engine/tests/snapshot_test.cpp)
target_link_libraries(wincust_tests PRIVATE wincust_core)
add_test(NAME wincust_tests COMMAND wincust_tests)
