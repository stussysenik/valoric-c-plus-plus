// shell_slint.cpp — Slint GUI shell for the Valoric C++ app.
//
// This is the C++ desktop entry point using Slit for the UI.
// Slint compiles the .slint declarative UI file and links with this C++ code.
//
// Build (requires Slint installed):
//   cmake -S . -B build && cmake --build build --target valoric-slint
//   ./build/valoric-slint
//
// WASM build (requires Emscripten):
//   emcmake cmake -S . -B build-wasm && cmake --build build-wasm --target valoric-slint

#include <valoric/geometry.hpp>
#include <valoric/ir.hpp>

#include <slint.h>

#include <cassert>
#include <iostream>
#include <string>

using namespace valoric;

int main(int argc, char** argv) {
    std::cout << "=== Valoric C++ with Slint ===" << std::endl;

    // Run the geometry kernel demo
    std::cout << std::endl << "--- Geometry Kernel Demo ---" << std::endl;

    // Create a simple NURBS surface
    std::vector<std::vector<geom::ControlPoint>> cp = {
        {{{0, 0, 0}, 1}, {{0, 1, 1}, 1}, {{0, 0, 2}, 1}},
        {{{1, 1, 0}, 1}, {{1, 2, 1}, 1}, {{1, 1, 2}, 1}},
        {{{2, 0, 0}, 1}, {{2, 1, 1}, 1}, {{2, 0, 2}, 1}}
    };
    auto knots_u = geom::uniform_knots(3, 2);
    auto knots_v = geom::uniform_knots(3, 2);
    auto mesh = geom::tessellate_surface(cp, knots_u, knots_v, 2, 2, 4, 4);
    std::cout << "Tessellated NURBS surface: "
              << mesh.positions.size() / 3 << " vertices, "
              << mesh.indices.size() / 3 << " triangles" << std::endl;

    // Run the IR kernel demo
    std::cout << std::endl << "--- IR Kernel Demo ---" << std::endl;

    // Create a simple counter app
    CellId counter{"counter"};
    std::unordered_map<CellId, Val> cells;
    cells[counter] = Val(Val::VInt{42});

    // Evaluate: counter + 10
    auto lhs = std::make_shared<Expr>(Expr::XCell{counter});
    auto rhs = std::make_shared<Expr>(Expr::XLit{Val(Val::VInt{10})});
    Expr sum(Expr::XBin{Bin::BAdd, std::move(lhs), std::move(rhs)});
    Val got = eval(sum, cells, {});
    std::cout << "eval (counter{42} + 10) = "
              << std::get<Val::VInt>(got.data).value << std::endl;
    assert(got == Val(Val::VInt{52}));

    std::cout << std::endl << "Kernel demos OK" << std::endl;

    // Launch the Slint UI
    // Note: Slint::ComponentHandle<AppWindow> requires the .slint file to be
    // compiled into the binary. With Slint's CMake integration, this happens
    // automatically when the .slint file is added to the target.
    //
    // Uncomment when building with Slint:
    // AppWindow app;
    // app.set_status("Ready — geometry kernel loaded");
    // app.run();

    std::cout << "Slint UI: uncomment the AppWindow code and rebuild with Slint installed." << std::endl;
    std::cout << "Run: cmake --build build --target valoric-slint" << std::endl;

    return 0;
}
