// test_ops.cpp — operations: apply, invert, coalesce, JSON patch navigation.

#include <valoric/ops.hpp>

#include <cassert>
#include <iostream>

using namespace valoric;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

int main() {
    // --- apply_op: Set ---
    {
        Json state = Json::obj({{"count", Json{0}}, {"name", Json{"alice"}}});
        Op op;
        op.name = "set count";
        op.fwd.push_back({"count", PatchVerb::Set, Json{Json::Null{}}, Json{5}});
        op.inv.push_back({"count", PatchVerb::Set, Json{Json::Null{}}, Json{0}});
        op.from = 0; op.to = 0;
        op.id = op_hash(op);
        Json r = apply_op(state, op);
        CHECK(obj_get(r, "count")->as_int() == 5);
        CHECK(obj_get(r, "name")->as_str() == "alice");
        // Original untouched
        CHECK(obj_get(state, "count")->as_int() == 0);
    }

    // --- invert + apply restores ---
    {
        Json state = Json::obj({{"x", Json{1}}});
        Op op;
        op.name = "inc";
        op.fwd.push_back({"x", PatchVerb::Set, Json{Json::Null{}}, Json{2}});
        op.inv.push_back({"x", PatchVerb::Set, Json{Json::Null{}}, Json{1}});
        op.id = op_hash(op);
        Json r = apply_op(state, op);
        CHECK(obj_get(r, "x")->as_int() == 2);
        Json undone = apply_op(r, invert(op));
        CHECK(obj_get(undone, "x")->as_int() == 1);
    }

    // --- op_hash is deterministic and content-based ---
    {
        Op a{"", "set", {{"a", PatchVerb::Set, Json{}, Json{1}}}, {}, 0, 0};
        a.id = op_hash(a);
        Op b = a;
        b.id = op_hash(b);
        CHECK(a.id == b.id);
        // Different content -> different hash
        Op c = a;
        c.fwd[0].newV = Json{2};
        c.id = op_hash(c);
        CHECK(a.id != c.id);
    }

    // --- coalesce: groups consecutive same-path Key events ---
    {
        std::vector<Event> evts;
        evts.push_back(Event{0, 0, Writer::Human, Kind::Key,
            Json::obj({{"p", Json{"count"}}, {"f", Json{0}}, {"t", Json{0}}})});
        evts.push_back(Event{1, 1, Writer::Human, Kind::Key,
            Json::obj({{"p", Json{"count"}}, {"f", Json{0}}, {"t", Json{1}}})});
        auto ops = coalesce(evts);
        CHECK(ops.size() == 1);
        CHECK(ops[0].fwd.size() == 1);
        CHECK(ops[0].fwd[0].path == "count");
        CHECK(ops[0].fwd[0].newV.as_int() == 1);
        // Apply the coalesced op
        Json st = Json::obj({{"count", Json{0}}});
        Json r = apply_op(st, ops[0]);
        CHECK(obj_get(r, "count")->as_int() == 1);
    }

    // --- coalesce: different writers split ---
    {
        std::vector<Event> evts;
        evts.push_back(Event{0, 0, Writer::Human, Kind::Key,
            Json::obj({{"p", Json{"a"}}, {"f", Json{0}}, {"t", Json{1}}})});
        evts.push_back(Event{1, 1, Writer::Golem, Kind::Key,
            Json::obj({{"p", Json{"b"}}, {"f", Json{0}}, {"t", Json{1}}})});
        auto ops = coalesce(evts);
        CHECK(ops.size() == 2);
    }

    // --- parse_path ---
    {
        auto segs = parse_path("a.b[2].c");
        CHECK(segs.size() == 3);
        CHECK(segs[0].key == "a" && !segs[0].idx.has_value());
        CHECK(segs[1].key == "b" && segs[1].idx == 2);
        CHECK(segs[2].key == "c" && !segs[2].idx.has_value());
    }

    // --- nested set ---
    {
        Json state = Json::obj({{"user", Json::obj({{"name", Json{"alice"}}})}});
        Op op;
        op.name = "set nested";
        op.fwd.push_back({"user.name", PatchVerb::Set, Json{}, Json{"bob"}});
        op.id = op_hash(op);
        Json r = apply_op(state, op);
        auto* user = obj_get(r, "user");
        CHECK(user != nullptr);
        CHECK(obj_get(*user, "name")->as_str() == "bob");
    }

    if (failures == 0) {
        std::cout << "test_ops: ALL PASS\n";
        return 0;
    }
    std::cerr << "test_ops: " << failures << " FAILURES\n";
    return 1;
}
