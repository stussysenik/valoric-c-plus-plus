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

add_executable(test_react tests/test_react.cpp)
target_link_libraries(test_react PRIVATE valoric)
add_test(NAME test_react COMMAND test_react)

add_executable(test_gen tests/test_gen.cpp)
target_link_libraries(test_gen PRIVATE valoric)
add_test(NAME test_gen COMMAND test_gen)

add_executable(test_anim tests/test_anim.cpp)
target_link_libraries(test_anim PRIVATE valoric)
add_test(NAME test_anim COMMAND test_anim)

add_executable(test_sect tests/test_sect.cpp)
target_link_libraries(test_sect PRIVATE valoric)
add_test(NAME test_sect COMMAND test_sect)

add_executable(test_vue tests/test_vue.cpp)
target_link_libraries(test_vue PRIVATE valoric)
add_test(NAME test_vue COMMAND test_vue)

add_executable(test_svelte tests/test_svelte.cpp)
target_link_libraries(test_svelte PRIVATE valoric)
add_test(NAME test_svelte COMMAND test_svelte)

add_executable(test_morph tests/test_morph.cpp)
target_link_libraries(test_morph PRIVATE valoric)
add_test(NAME test_morph COMMAND test_morph)

add_executable(test_next tests/test_next.cpp)
target_link_libraries(test_next PRIVATE valoric)
add_test(NAME test_next COMMAND test_next)

add_executable(test_lit tests/test_lit.cpp)
target_link_libraries(test_lit PRIVATE valoric)
add_test(NAME test_lit COMMAND test_lit)

# Slint GUI (optional — requires Slint to be installed)
# Point Slint_DIR to the SDK's lib/cmake/Slint when configuring, e.g.:
#   cmake -S . -B build -DSlint_DIR=$HOME/slint-sdk/Slint-cpp-1.17.1-Darwin-arm64/lib/cmake/Slint
if(NOT Slint_DIR AND DEFINED ENV{SLINT_DIR})
    set(Slint_DIR "$ENV{SLINT_DIR}")
endif()
find_package(Slint QUIET)
if(Slint_FOUND)
    add_executable(valoric-slint src/shell_slint.cpp)
    target_link_libraries(valoric-slint PRIVATE valoric Slint::Slint)
    slint_target_sources(valoric-slint ui/app.slint)
    target_compile_definitions(valoric-slint PRIVATE SLINT_FEATURE_ENABLE_OPENGL)
    # Ensure the binary finds libslint_cpp.dylib at runtime.
    # Slint_DIR = <sdk>/lib/cmake/Slint, so the lib dir is <sdk>/lib.
    set_target_properties(valoric-slint PROPERTIES
        BUILD_RPATH "${Slint_DIR}/../.."
        INSTALL_RPATH "${Slint_DIR}/../..")
    # The GUI needs a display server. It is NOT added to ctest automatically
    # because headless environments (no display) will bus-error at window
    # creation. Run it manually: ./build/valoric-slint
else()
    message(STATUS "Slint not found — skipping valoric-slint target. Set Slint_DIR to build the GUI.")
endif()
