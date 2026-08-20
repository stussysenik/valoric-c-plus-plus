// test_morph.cpp — cell survival policy across regenerations.

#include <valoric/gen.hpp>
#include <valoric/morph.hpp>

#include <cassert>
#include <iostream>

using namespace valoric;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

int main() {
    // --- Identical docs: everything kept, nothing added/gone/retyped ---
    auto a = create_counter_doc();
    auto b = create_counter_doc();
    auto f = morph_survive(a, b);
    CHECK(f.kept.size() == 1);    // "counter" cell
    CHECK(f.added.empty());
    CHECK(f.gone.empty());
    CHECK(f.retyped.empty());
    CHECK(morph_stable(f));

    // --- Different doc: cells added and gone ---
    auto counter = create_counter_doc();
    auto todo = create_todo_doc();
    auto f2 = morph_survive(counter, todo);
    CHECK(!f2.kept.empty() || !f2.added.empty() || !f2.gone.empty());
    CHECK(!morph_stable(f2));
    // "counter" cell is gone in todo doc.
    bool found_gone = false;
    for (const auto& id : f2.gone) if (id.value == "counter") found_gone = true;
    CHECK(found_gone);

    // --- Retype: same cell id, different type ---
    App host;
    host.version = 0;
    host.cells.push_back({CellId{"x"}, Ty{Ty::TInt{}}, Val{Val::VInt{1}}, std::nullopt});
    host.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Between, {}}}, Style{}, Role::RBody};

    App next;
    next.version = 0;
    next.cells.push_back({CellId{"x"}, Ty{Ty::TStr{}}, Val{Val::VStr{"hi"}}, std::nullopt});
    next.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Between, {}}}, Style{}, Role::RBody};

    auto f3 = morph_survive(host, next);
    CHECK(f3.retyped.size() == 1);
    CHECK(f3.retyped[0].value == "x");
    CHECK(f3.kept.empty());
    CHECK(!morph_stable(f3));

    // --- Fate string is non-empty ---
    CHECK(!morph_fate_str(f).empty());
    CHECK(morph_fate_str(f).find("kept") != std::string::npos);

    // --- Determinism ---
    CHECK(morph_survive(a, b).kept.size() == morph_survive(a, b).kept.size());

    if (failures == 0) {
        std::cout << "test_morph: ALL PASS\n";
        return 0;
    }
    std::cerr << "test_morph: " << failures << " FAILURES\n";
    return 1;
}
