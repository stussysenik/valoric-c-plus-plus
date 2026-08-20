// test_sect.cpp — section welding: rank, collision, weld, fractional positions.

#include <valoric/gen.hpp>
#include <valoric/ir.hpp>
#include <valoric/sect.hpp>

#include <cassert>
#include <iostream>

using namespace valoric;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

int main() {
    // --- sect_rank: declared order first, then the rest ---
    std::vector<std::string> all = {"foot", "hero", "feat", "hours"};
    std::vector<std::string> order = {"hero", "feat", "hours", "foot"};
    auto ranked = sect_rank(all, order);
    CHECK(ranked.size() == 4);
    CHECK(ranked[0] == "hero");
    CHECK(ranked[1] == "feat");
    CHECK(ranked[2] == "hours");
    CHECK(ranked[3] == "foot");

    // --- sect_rank: unknown names in `all` are appended ---
    std::vector<std::string> all2 = {"hero", "feat", "extra"};
    std::vector<std::string> order2 = {"feat", "hero"};
    auto ranked2 = sect_rank(all2, order2);
    CHECK(ranked2.size() == 3);
    CHECK(ranked2[0] == "feat");
    CHECK(ranked2[1] == "hero");
    CHECK(ranked2[2] == "extra");

    // --- pos_mid: between empty bounds ---
    CHECK(pos_mid("", "") > "");
    auto m1 = pos_mid("", "");
    auto m2 = pos_mid(m1, "");
    CHECK(m1 < m2); // ascending order

    // --- pos_mid: between two bounds ---
    CHECK(pos_mid("a", "c") == "b");

    // --- pos_spread: ascending order ---
    auto sp = pos_spread(5);
    CHECK(sp.size() == 5);
    for (size_t i = 1; i < sp.size(); ++i) CHECK(sp[i - 1] < sp[i]);

    // --- copy_app: independent copy with valid pointers ---
    auto orig = create_counter_doc();
    auto copy = copy_app(orig);
    CHECK(copy.version == orig.version);
    CHECK(copy.cells.size() == orig.cells.size());
    CHECK(copy.root.id == orig.root.id);
    // Mutate copy, original unaffected.
    copy.cells[0].id = CellId{"mutated"};
    CHECK(orig.cells[0].id.value != "mutated");

    // --- sect_weld: collision on shared cell id is refused ---
    auto host = create_counter_doc();
    auto guest = create_counter_doc(); // shares cell id "counter"
    auto res = sect_weld(host, guest, 0);
    CHECK(!res.ok);
    CHECK(res.refusal.what == "cell");

    // --- sect_weld: unique ids weld successfully ---
    auto host2 = create_counter_doc();
    auto guest2 = create_gallery_doc();
    // Rename guest root to avoid collision.
    guest2.root.id = NodeId{"gallery_section"};
    // Rename guest node ids.
    auto res2 = sect_weld(host2, guest2, 0);
    CHECK(res2.ok);
    CHECK(res2.app.cells.size() == host2.cells.size() + guest2.cells.size());

    // --- sect_weld: clamping at index beyond size appends ---
    auto host3 = create_counter_doc();
    auto guest3 = create_gallery_doc();
    guest3.root.id = NodeId{"g3"};
    auto res3 = sect_weld(host3, guest3, 999);
    CHECK(res3.ok);

    // --- sect_insert: leaf returns nullopt ---
    NodeKind textKind{NodeKind::NText{"hi"}};
    ChildEntry e;
    e.kind = &textKind;
    CHECK(!sect_insert(NodeKind{NodeKind::NText{"x"}}, e, 0).has_value());

    // --- sect_insert: stack returns a value ---
    auto stackKind = NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Between, {}}};
    auto inserted = sect_insert(stackKind, e, 0);
    CHECK(inserted.has_value());

    if (failures == 0) {
        std::cout << "test_sect: ALL PASS\n";
        return 0;
    }
    std::cerr << "test_sect: " << failures << " FAILURES\n";
    return 1;
}
