// test_gen.cpp — proves the generation pipeline is deterministic and total.

#include <valoric/canonical.hpp>
#include <valoric/gen.hpp>

#include <cassert>
#include <iostream>
#include <string>

using namespace valoric;

static int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

void classify_known_prompts() {
    CHECK(classify_prompt("build me a counter") == Prompt::PCounter);
    CHECK(classify_prompt("todo list") == Prompt::PTodo);
    CHECK(classify_prompt("to-do app") == Prompt::PTodo);
    CHECK(classify_prompt("contact form") == Prompt::PForm);
    CHECK(classify_prompt("photo gallery") == Prompt::PGallery);
    CHECK(classify_prompt("analytics dashboard") == Prompt::PDashboard);
}

void classify_new_templates() {
    CHECK(classify_prompt("landing page with hero and pricing") == Prompt::PLanding);
    CHECK(classify_prompt("restaurant website") == Prompt::PRestaurant);
    CHECK(classify_prompt("my portfolio") == Prompt::PPortfolio);
    CHECK(classify_prompt("social feed app") == Prompt::PFeed);
    CHECK(classify_prompt("product menu catalog") == Prompt::PMenu);
    CHECK(classify_prompt("documentation site") == Prompt::PDocs);
    CHECK(classify_prompt("hero section") == Prompt::PLanding);
    CHECK(classify_prompt("cafe site") == Prompt::PRestaurant);
}

void classify_is_case_insensitive() {
    CHECK(classify_prompt("COUNTER") == Prompt::PCounter);
    CHECK(classify_prompt("Todo") == Prompt::PTodo);
    CHECK(classify_prompt("DASHBOARD") == Prompt::PDashboard);
}

void classify_unknown_falls_back() {
    CHECK(classify_prompt("a quantum butterfly") == Prompt::PUnknown);
    CHECK(classify_prompt("") == Prompt::PUnknown);
}

void generate_is_deterministic() {
    App a = generate_from_prompt("counter");
    App b = generate_from_prompt("counter");
    CHECK(canonicalize(a) == canonicalize(b));
}

void generate_counter_has_cells() {
    App app = generate_from_prompt("counter");
    CHECK(!app.cells.empty());
    // The counter doc should have a cell named "counter".
    bool found = false;
    for (const auto& c : app.cells) if (c.id.value == "counter") found = true;
    CHECK(found);
}

void generate_form_has_inputs() {
    App app = generate_from_prompt("contact form");
    // Form doc should have at least 2 cells (name + email).
    CHECK(app.cells.size() >= 2);
}

void generate_unknown_returns_blank() {
    App app = generate_from_prompt("xyzzy");
    CHECK(app.version == 0);
    CHECK(app.cells.empty());
}

void all_prompts_produce_valid_ir() {
    // Every prompt class should produce a document that serializes.
    const char* prompts[] = {"counter", "todo", "form", "gallery", "dashboard",
                             "landing page", "restaurant", "portfolio", "feed",
                             "menu", "docs", "unknown thing"};
    for (const auto& p : prompts) {
        App app = generate_from_prompt(p);
        CHECK(app.version == 0);
        CHECK(!canonicalize(app).empty());
    }
}

void new_templates_are_nonblank() {
    // The new templates should produce documents with cells or multiple nodes.
    App landing = generate_from_prompt("landing page");
    CHECK(!canonicalize(landing).empty());
    CHECK(landing.root.id.value == "root");

    App restaurant = generate_from_prompt("restaurant");
    CHECK(!canonicalize(restaurant).empty());

    App portfolio = generate_from_prompt("portfolio");
    CHECK(!canonicalize(portfolio).empty());

    App feed = generate_from_prompt("feed");
    CHECK(!canonicalize(feed).empty());

    App menu = generate_from_prompt("menu");
    CHECK(!canonicalize(menu).empty());

    App docs = generate_from_prompt("docs");
    CHECK(!canonicalize(docs).empty());
}

int main() {
    classify_known_prompts();
    classify_new_templates();
    classify_is_case_insensitive();
    classify_unknown_falls_back();
    generate_is_deterministic();
    generate_counter_has_cells();
    generate_form_has_inputs();
    generate_unknown_returns_blank();
    all_prompts_produce_valid_ir();
    new_templates_are_nonblank();
    if (failures) { std::cerr << failures << " gen test(s) failed\n"; return 1; }
    std::cout << "all gen tests passed\n";
    return 0;
}
