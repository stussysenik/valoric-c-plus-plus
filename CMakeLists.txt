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

add_executable(test_geometry tests/test_geometry.cpp)
target_link_libraries(test_geometry PRIVATE valoric)
add_test(NAME test_geometry COMMAND test_geometry)

add_executable(test_canonical tests/test_canonical.cpp)
target_link_libraries(test_canonical PRIVATE valoric)
add_test(NAME test_canonical COMMAND test_canonical)

add_executable(test_emit tests/test_emit.cpp)
target_link_libraries(test_emit PRIVATE valoric)
add_test(NAME test_emit COMMAND test_emit)

add_executable(test_html tests/test_html.cpp)
target_link_libraries(test_html PRIVATE valoric)
add_test(NAME test_html COMMAND test_html)

add_executable(test_gen tests/test_gen.cpp)
target_link_libraries(test_gen PRIVATE valoric)
add_test(NAME test_gen COMMAND test_gen)

# Slint GUI (optional — requires Slint to be installed)
# When Slint is available, this builds the desktop app with the .slint UI.
# When it's not, the rest of the build still works.
find_package(Slint QUIET)
if(Slint_FOUND)
    add_executable(valoric-slint src/shell_slint.cpp)
    target_link_libraries(valoric-slint PRIVATE valoric)
    slint_target_sources(valoric-slint ui/app.slint)
    target_compile_definitions(valoric-slint PRIVATE SLINT_FEATURE_ENABLE_OPENGL)
    add_test(NAME valoric-slint COMMAND valoric-slint)
else()
    message(STATUS "Slint not found — skipping valoric-slint target. Install Slint to build the GUI.")
endif()
