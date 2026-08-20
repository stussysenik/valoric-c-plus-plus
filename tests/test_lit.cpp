// test_lit.cpp — proves the Lit target emits a valid web component.

#include <valoric/gen.hpp>
#include <valoric/targets/lit.hpp>

#include <cassert>
#include <iostream>
#include <string>

using namespace valoric;
using namespace valoric::targets;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

int main() {
    // --- Counter doc: class structure + reactive property ---
    {
        App app = generate_from_prompt("counter");
        LitTarget target;
        emit_app(target, app);
        std::string out = target.str();
        CHECK(out.find("import { LitElement, html, css } from 'lit'") != std::string::npos);
        CHECK(out.find("@customElement('app-root')") != std::string::npos);
        CHECK(out.find("class AppRoot extends LitElement") != std::string::npos);
        CHECK(out.find("@property() counter = 0") != std::string::npos);
        CHECK(out.find("render()") != std::string::npos);
        CHECK(out.find("return html`") != std::string::npos);
    }

    // --- Action handler uses @click ---
    {
        App app = generate_from_prompt("counter");
        LitTarget target;
        emit_app(target, app);
        std::string out = target.str();
        CHECK(out.find("@click") != std::string::npos);
    }

    // --- Each node emits .map() ---
    {
        App app = generate_from_prompt("todo list");
        LitTarget target;
        emit_app(target, app);
        std::string out = target.str();
        CHECK(out.find(".map((item)") != std::string::npos);
    }

    // --- Determinism ---
    {
        App app = generate_from_prompt("landing page");
        LitTarget t1, t2;
        emit_app(t1, app);
        emit_app(t2, app);
        CHECK(t1.str() == t2.str());
    }

    if (failures) { std::cerr << failures << " lit test(s) failed\n"; return 1; }
    std::cout << "all lit tests passed\n";
    return 0;
}
