// shell_slint.cpp — Slint GUI shell for the Valoric C++ desktop app.
//
// This is the C++ desktop entry point using Slint for the UI. Slint compiles
// the .slint declarative UI file and links with this C++ code. The GUI wires
// the kernel (gen pipeline + emit pipeline) to a native desktop window.
//
// Build (requires Slint installed):
//   cmake -S . -B build -DSlint_DIR=<sdk>/lib/cmake/Slint && cmake --build build --target valoric-slint
//   ./build/valoric-slint

#include <valoric/canonical.hpp>
#include <valoric/gen.hpp>
#include <valoric/geometry.hpp>
#include <valoric/ir.hpp>
#include <valoric/targets/html.hpp>

#include <slint.h>

#include "app.h"  // generated from ui/app.slint by slint_target_sources()

#include <cassert>
#include <iostream>
#include <string>

using namespace valoric;
using namespace valoric::geom;

// The AppWindow class is auto-generated from ui/app.slint by slint_target_sources().
// Its public API (from the generated app.h):
//   auto on_load_template(callback)  -> wire the template loader
//   auto on_generate(callback)      -> wire the prompt generator
//   auto set_status(string)         -> update the status bar
//   auto set_ir_document(string)    -> update the IR document display
//   auto show() / run()             -> show the window and start the event loop

int main(int argc, char** argv) {
    std::cout << "=== Valoric C++ with Slint ===" << std::endl;

    // Run the geometry kernel demo (proves the kernel is loaded).
    std::vector<std::vector<ControlPoint>> cp = {
        {{{0, 0, 0}, 1}, {{0, 1, 1}, 1}, {{0, 0, 2}, 1}},
        {{{1, 1, 0}, 1}, {{1, 2, 1}, 1}, {{1, 1, 2}, 1}},
        {{{2, 0, 0}, 1}, {{2, 1, 1}, 1}, {{2, 0, 2}, 1}}
    };
    auto knots_u = uniform_knots(3, 2);
    auto knots_v = uniform_knots(3, 2);
    auto mesh = tessellate_surface(cp, knots_u, knots_v, 2, 2, 4, 4);
    std::cout << "Geometry kernel: " << mesh.positions.size() / 3 << " vertices, "
              << mesh.indices.size() / 3 << " triangles" << std::endl;

    // Run the IR kernel demo.
    CellId counter{"counter"};
    std::unordered_map<CellId, Val> cells;
    cells[counter] = Val{Val::VInt{42}};
    auto lhs = std::make_shared<Expr>(Expr::XCell{counter});
    auto rhs = std::make_shared<Expr>(Expr::XLit{Val{Val::VInt{10}}});
    Expr sum{Expr::XBin{Bin::BAdd, std::move(lhs), std::move(rhs)}};
    Val got = eval(sum, cells, {});
    std::cout << "IR kernel: eval (counter{42} + 10) = "
              << std::get<Val::VInt>(got.data).value << std::endl;
    assert(got == Val{Val::VInt{52}});

    // Launch the Slint GUI.
    std::cout << "Launching Slint GUI..." << std::endl;

    auto app = std::make_shared<AppWindow>();

    // Wire the template loader callback.
    app->on_load_template([](slint::SharedString tpl) {
        std::string name{tpl};
        std::cout << "[Slint] load-template: " << name << std::endl;
        // In a full build this would load a named template into the canvas.
    });

    // Wire the prompt generator callback.
    app->on_generate([](slint::SharedString prompt) {
        std::string p{prompt};
        std::cout << "[Slint] generate: " << p << std::endl;
        App doc = generate_from_prompt(p);
        targets::HtmlTarget target;
        emit_app(target, doc);
        std::cout << "[Slint] generated " << target.str().size() << " bytes of HTML" << std::endl;
    });

    app->set_status("Ready — geometry + IR kernels loaded");

    // Show the window and run the event loop.
    // NOTE: Slint requires a display server. In headless environments this
    // will fail — that's expected. The kernel demos above prove the library
    // loads and works; the GUI needs a real desktop session.
    std::cout << "[Slint] Showing window (requires a display server)..." << std::endl;
    try {
        app->show();
        app->run();
    } catch (const std::exception& e) {
        std::cerr << "[Slint] GUI error (no display?): " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
