// test_emit.cpp — proves the emit walk is exhaustive and visits every node.
//
// A probe Target records which virtual methods the walk invokes. We build an
// IR document that exercises every NodeKind variant and verify the probe saw
// all 9. This is the gate that keeps the multi-platform claim honest: if a
// NodeKind variant is added, this test breaks until a Target implements it.

#include <valoric/emit.hpp>

#include <cassert>
#include <iostream>
#include <set>
#include <string>

using namespace valoric;

// A probe target that records which NodeKind visitor was called.
class ProbeTarget : public Target {
public:
    std::set<std::string> seen;

    void enter_stack(const EmitContext&, const Node&, const NodeKind::NStack&) override { seen.insert("stack"); }
    void enter_each(const EmitContext&, const Node&, const NodeKind::NEach&) override { seen.insert("each"); }
    void enter_grid(const EmitContext&, const Node&, const NodeKind::NGrid&) override { seen.insert("grid"); }
    void enter_screen(const EmitContext&, const Node&, const NodeKind::NScreen&) override { seen.insert("screen"); }
    void emit_text(const EmitContext&, const Node&, const NodeKind::NText&) override { seen.insert("text"); }
    void emit_button(const EmitContext&, const Node&, const NodeKind::NButton&) override { seen.insert("button"); }
    void emit_input(const EmitContext&, const Node&, const NodeKind::NInput&) override { seen.insert("input"); }
    void emit_img(const EmitContext&, const Node&, const NodeKind::NImg&) override { seen.insert("img"); }
    void emit_checkout(const EmitContext&, const Node&, const NodeKind::NCheckout&) override { seen.insert("checkout"); }
};

static int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

// An IR document plus the storage that owns the NodeKind objects its
// ChildEntry pointers reference. The storage MUST outlive the walk.
struct DocWithStorage {
    std::vector<NodeKind> storage;
    App app;
};

// Build a document whose root stack contains one child of every NodeKind.
// ChildEntry.kind is a raw pointer into the returned DocWithStorage.storage.
static DocWithStorage build_exhaustive_doc() {
    DocWithStorage d;
    d.storage.reserve(16);
    auto alloc = [&](NodeKind k) -> NodeKind* {
        d.storage.push_back(std::move(k));
        return &d.storage.back();
    };

    ChildEntry text_child{NodeId{"t1"}, "0", alloc(NodeKind(NodeKind::NText{"hello"})), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry button_child{NodeId{"b1"}, "1", alloc(NodeKind(NodeKind::NButton{"OK", ActionData(ActionData::AIncr{CellId{"counter"}})})), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry input_child{NodeId{"i1"}, "2", alloc(NodeKind(NodeKind::NInput{CellId{"name"}, "Name"})), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry img_child{NodeId{"g1"}, "3", alloc(NodeKind(NodeKind::NImg{"pic.png", "a pic"})), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry checkout_child{NodeId{"c1"}, "4", alloc(NodeKind(NodeKind::NCheckout{"Pay", CellId{"cart"}})), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    // each, grid, screen have empty child lists here (proves the container
    // itself is visited without requiring nested children).
    ChildEntry each_child{NodeId{"e1"}, "5", alloc(NodeKind(NodeKind::NEach{CellId{"items"}, {}})), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry grid_child{NodeId{"r1"}, "6", alloc(NodeKind(NodeKind::NGrid{Cols::C3, SpaceRank::GroupPad, {}})), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry screen_child{NodeId{"s1"}, "7", alloc(NodeKind(NodeKind::NScreen{CellId{"screen"}, {}})), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    d.app.version = 0;
    d.app.cells.push_back({CellId{"counter"}, Ty(Ty::TInt{}), Val(Val::VInt{0}), std::nullopt});
    d.app.cells.push_back({CellId{"name"}, Ty(Ty::TStr{}), Val(Val::VStr{""}), std::nullopt});
    d.app.cells.push_back({CellId{"items"}, Ty(Ty::TList{std::make_shared<Ty>(Ty(Ty::TInt{}))}), Val(Val::VList{Ty(Ty::TInt{}), {}}), std::nullopt});
    d.app.cells.push_back({CellId{"screen"}, Ty(Ty::TInt{}), Val(Val::VInt{0}), std::nullopt});
    d.app.cells.push_back({CellId{"cart"}, Ty(Ty::TInt{}), Val(Val::VInt{0}), std::nullopt});

    d.app.root = Node{NodeId{"root"},
                      NodeKind(NodeKind::NStack{Dir::DV, SpaceRank::Between,
                                      {text_child, button_child, input_child, img_child,
                                       checkout_child, each_child, grid_child, screen_child}}),
                      Style{}, Role::RBody};
    return d;
}

void walk_visits_every_kind() {
    DocWithStorage d = build_exhaustive_doc();
    ProbeTarget probe;
    emit_app(probe, d.app);

    // The walk should have visited the root (stack) plus 8 distinct children.
    CHECK(probe.seen.count("stack"));
    CHECK(probe.seen.count("text"));
    CHECK(probe.seen.count("button"));
    CHECK(probe.seen.count("input"));
    CHECK(probe.seen.count("img"));
    CHECK(probe.seen.count("checkout"));
    CHECK(probe.seen.count("each"));
    CHECK(probe.seen.count("grid"));
    CHECK(probe.seen.count("screen"));
    CHECK(probe.seen.size() == 9);
}

void walk_respects_child_nesting() {
    // A stack with a text child: both should be visited.
    DocWithStorage d;
    d.storage.reserve(4);
    auto alloc = [&](NodeKind k) -> NodeKind* {
        d.storage.push_back(std::move(k));
        return &d.storage.back();
    };
    ChildEntry inner{NodeId{"inner"}, "0", alloc(NodeKind(NodeKind::NText{"hi"})), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    d.app.version = 0;
    d.app.root = Node{NodeId{"root"},
                      NodeKind(NodeKind::NStack{Dir::DH, SpaceRank::Within, {inner}}),
                      Style{}, Role::RBody};

    ProbeTarget probe;
    emit_app(probe, d.app);
    CHECK(probe.seen.count("stack"));
    CHECK(probe.seen.count("text"));
}

int main() {
    walk_visits_every_kind();
    walk_respects_child_nesting();
    if (failures) { std::cerr << failures << " emit test(s) failed\n"; return 1; }
    std::cout << "all emit tests passed\n";
    return 0;
}
