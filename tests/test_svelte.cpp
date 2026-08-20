// test_svelte.cpp — proves the Svelte target emits valid, deterministic markup.

#include <valoric/gen.hpp>
#include <valoric/targets/svelte.hpp>

#include <cassert>
#include <iostream>
#include <string>

using namespace valoric;
using namespace valoric::targets;

static int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

void emits_script_block() {
    App app = generate_from_prompt("counter");
    SvelteTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("<script>") != std::string::npos);
    CHECK(out.find("</script>") != std::string::npos);
}

void emits_let_bindings() {
    App app = generate_from_prompt("counter");
    SvelteTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("let counter = 0") != std::string::npos);
}

void emits_each_block_for_each_node() {
    // A doc with an NEach node should emit {#each}.
    App app = generate_from_prompt("todo list");
    SvelteTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("{#each") != std::string::npos);
    CHECK(out.find("{/each}") != std::string::npos);
}

void emits_on_click() {
    App app = generate_from_prompt("counter");
    SvelteTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("on:click") != std::string::npos);
}

void emits_deterministic() {
    App app = generate_from_prompt("restaurant");
    SvelteTarget t1, t2;
    emit_app(t1, app);
    emit_app(t2, app);
    CHECK(t1.str() == t2.str());
}

void emits_restaurant_template() {
    App app = generate_from_prompt("restaurant");
    SvelteTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("repeat(2,1fr)") != std::string::npos); // menu grid 2 cols
}

int main() {
    emits_script_block();
    emits_let_bindings();
    emits_each_block_for_each_node();
    emits_on_click();
    emits_deterministic();
    emits_restaurant_template();
    if (failures) { std::cerr << failures << " svelte test(s) failed\n"; return 1; }
    std::cout << "all svelte tests passed\n";
    return 0;
}
