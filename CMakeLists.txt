cmake_minimum_required(VERSION 4.0)
project(valoric-cpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Header-only library
add_library(valoric INTERFACE)
target_include_directories(valoric INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# CLI shell
add_executable(valoric-shell src/shell.cpp)
target_link_libraries(valoric-shell PRIVATE valoric)

# Tests
enable_testing()
add_executable(test_valoric tests/test.cpp)
target_link_libraries(test_valoric PRIVATE valoric)
add_test(NAME test_valoric COMMAND test_valoric)
