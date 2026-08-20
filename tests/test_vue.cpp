// test_vue.cpp — proves the Vue target emits valid, deterministic SFC markup.

#include <valoric/gen.hpp>
#include <valoric/targets/vue.hpp>

#include <cassert>
#include <iostream>
#include <string>

using namespace valoric;
using namespace valoric::targets;

static int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

void emits_sfc_structure() {
    App app = generate_from_prompt("counter");
    VueTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("<script setup>") != std::string::npos);
    CHECK(out.find("</script>") != std::string::npos);
    CHECK(out.find("<template>") != std::string::npos);
    CHECK(out.find("</template>") != std::string::npos);
}

void emits_ref_import_when_cells() {
    App app = generate_from_prompt("counter");
    VueTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("import { ref } from 'vue'") != std::string::npos);
    CHECK(out.find("const counter = ref(0)") != std::string::npos);
}

void emits_no_ref_import_when_blank() {
    App app = generate_from_prompt("xyzzy");
    VueTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("import { ref } from 'vue'") == std::string::npos);
}

void emits_action_binding() {
    App app = generate_from_prompt("counter");
    VueTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("@click") != std::string::npos);
    CHECK(out.find("counter++") != std::string::npos);
}

void emits_deterministic() {
    App app = generate_from_prompt("landing page");
    VueTarget t1, t2;
    emit_app(t1, app);
    emit_app(t2, app);
    CHECK(t1.str() == t2.str());
}

void emits_landing_template() {
    App app = generate_from_prompt("landing page");
    VueTarget target;
    emit_app(target, app);
    std::string out = target.str();
    CHECK(out.find("Get started") != std::string::npos);
    CHECK(out.find("repeat(3,1fr)") != std::string::npos); // features grid
}

int main() {
    emits_sfc_structure();
    emits_ref_import_when_cells();
    emits_no_ref_import_when_blank();
    emits_action_binding();
    emits_deterministic();
    emits_landing_template();
    if (failures) { std::cerr << failures << " vue test(s) failed\n"; return 1; }
    std::cout << "all vue tests passed\n";
    return 0;
}
