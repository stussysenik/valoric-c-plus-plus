// test_canonical.cpp — byte-stable JSON round-trip for the full IR.
//
// Proves:
//   1. emit(j) is deterministic (sorted keys, no whitespace, integer-only).
//   2. parse(emit(j)) == j for every Json shape.
//   3. deserialize(canonicalize(app)) == App for representative documents.
//   4. Float inputs are refused (canonical JSON is integer-only).

#include <valoric/canonical.hpp>

#include <cassert>
#include <iostream>
#include <string>

using namespace valoric;

static int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

// ---------------------------------------------------------------------------
// Json primitives
// ---------------------------------------------------------------------------

void json_primitives() {
    CHECK(emit(Json(Json::Null{})) == "null");
    CHECK(emit(Json(true)) == "true");
    CHECK(emit(Json(false)) == "false");
    CHECK(emit(Json(int64_t{0})) == "0");
    CHECK(emit(Json(int64_t{-42})) == "-42");
    CHECK(emit(Json(std::string("hi"))) == "\"hi\"");
    CHECK(emit(Json(std::string("a\"b"))) == "\"a\\\"b\"");
    CHECK(emit(Json(std::string("line1\nline2"))) == "\"line1\\nline2\"");
}

void json_arrays() {
    CHECK(emit(Json(Json::Arr{})) == "[]");
    CHECK(emit(Json(Json::Arr{Json(int64_t{1}), Json(int64_t{2}), Json(int64_t{3})})) == "[1,2,3]");
}

void json_objects_sorted() {
    // Keys must be sorted lexicographically regardless of insertion order.
    auto j = Json::obj({{"z", Json(int64_t{1})}, {"a", Json(int64_t{2})}, {"m", Json(int64_t{3})}});
    CHECK(emit(j) == "{\"a\":2,\"m\":3,\"z\":1}");
}

void json_round_trip() {
    const char* cases[] = {
        "null", "true", "false", "0", "-42",
        "\"hello\"",
        "[1,2,3]",
        "{\"a\":1}",
        "{\"a\":1,\"b\":[true,false,null]}",
        "{\"nested\":{\"x\":1,\"y\":2},\"arr\":[1,[2,3]]}",
    };
    for (const auto& c : cases) {
        auto j = parse_json(c);
        CHECK(emit(j) == c);
    }
}

void json_float_refused() {
    bool threw = false;
    try { parse_json("1.5"); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { parse_json("{\"a\":0.5}"); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
}

// ---------------------------------------------------------------------------
// IR value round-trip
// ---------------------------------------------------------------------------

void val_round_trip() {
    // eq_val for structural equality (operator== compares shared_ptr by identity).
    CHECK(eq_val(parse_val(to_json(Val(Val::VInt{42}))), Val(Val::VInt{42})));
    CHECK(eq_val(parse_val(to_json(Val(Val::VStr{"hello"}))), Val(Val::VStr{"hello"})));
    CHECK(eq_val(parse_val(to_json(Val(Val::VBool{true}))), Val(Val::VBool{true})));
    CHECK(eq_val(parse_val(to_json(Val(Val::VInt{0}))), Val(Val::VInt{0})));

    // List of ints.
    Val list_int{Val::VList{Ty(Ty::TInt{}), {Val(Val::VInt{1}), Val(Val::VInt{2}), Val(Val::VInt{3})}}};
    CHECK(eq_val(parse_val(to_json(list_int)), list_int));

    // Record.
    Val rec{Val::VRec{{{"name", Val(Val::VStr{"x"})}, {"age", Val(Val::VInt{30})}}}};
    CHECK(eq_val(parse_val(to_json(rec)), rec));

    // Nested list of records.
    Val lr{Val::VList{
        Ty(Ty::TRec{{{"v", Ty(Ty::TInt{})}}}),
        {Val(Val::VRec{{{"v", Val(Val::VInt{1})}}}), Val(Val::VRec{{{"v", Val(Val::VInt{2})}}})}}};
    CHECK(eq_val(parse_val(to_json(lr)), lr));
}

void ty_round_trip() {
    // Structural equality (eq_ty), not operator==, because TList/TRec hold
    // shared_ptr<Ty> which compares by pointer identity.
    CHECK(eq_ty(parse_ty(to_json(Ty(Ty::TInt{}))), Ty(Ty::TInt{})));
    CHECK(eq_ty(parse_ty(to_json(Ty(Ty::TStr{}))), Ty(Ty::TStr{})));
    CHECK(eq_ty(parse_ty(to_json(Ty(Ty::TBool{}))), Ty(Ty::TBool{})));

    Ty list_str{Ty::TList{std::make_shared<Ty>(Ty(Ty::TStr{}))}};
    CHECK(eq_ty(parse_ty(to_json(list_str)), list_str));

    Ty rec{Ty::TRec{{{"x", Ty(Ty::TInt{})}, {"y", Ty(Ty::TStr{})}}}};
    CHECK(eq_ty(parse_ty(to_json(rec)), rec));

    Ty inner_rec{Ty::TRec{{{"name", Ty(Ty::TStr{})}}}};
    Ty nested{Ty::TList{std::make_shared<Ty>(inner_rec)}};
    CHECK(eq_ty(parse_ty(to_json(nested)), nested));
}

void expr_round_trip() {
    // Compare via Json::operator== (structural) because Expr::operator==
    // compares shared_ptr<Expr> by pointer identity.
    auto round_trip_eq = [](const Expr& e) {
        return to_json(parse_expr(to_json(e))) == to_json(e);
    };
    CHECK(round_trip_eq(Expr(Expr::XLit{Val(Val::VInt{7})})));
    CHECK(round_trip_eq(Expr(Expr::XCell{CellId{"counter"}})));
    CHECK(round_trip_eq(Expr(Expr::XField{"name"})));

    Expr bin(Expr::XBin{Bin::BAdd,
                std::make_shared<Expr>(Expr::XCell{CellId{"counter"}}),
                std::make_shared<Expr>(Expr::XLit{Val(Val::VInt{10})})});
    CHECK(round_trip_eq(bin));

    Expr fn(Expr::XFn{Fn(Fn::FUpper{}), std::make_shared<Expr>(Expr::XField{"name"})});
    CHECK(round_trip_eq(fn));
}

void fn_round_trip() {
    CHECK(parse_fn(to_json_fn(Fn(Fn::FIdStr{}))) == Fn(Fn::FIdStr{}));
    CHECK(parse_fn(to_json_fn(Fn(Fn::FUpper{}))) == Fn(Fn::FUpper{}));
    CHECK(parse_fn(to_json_fn(Fn(Fn::FShowInt{}))) == Fn(Fn::FShowInt{}));
    CHECK(parse_fn(to_json_fn(Fn(Fn::FShowBool{}))) == Fn(Fn::FShowBool{}));
    CHECK(parse_fn(to_json_fn(Fn(Fn::FReadInt{}))) == Fn(Fn::FReadInt{}));
    CHECK(parse_fn(to_json_fn(Fn(Fn::FCount{}))) == Fn(Fn::FCount{}));
    CHECK(parse_fn(to_json_fn(Fn(Fn::FProject{"name"}))) == Fn(Fn::FProject{"name"}));
    CHECK(parse_fn(to_json_fn(Fn(Fn::FSort{"age", Ord::Up}))) == Fn(Fn::FSort{"age", Ord::Up}));
    CHECK(parse_fn(to_json_fn(Fn(Fn::FSort{"age", Ord::Down}))) == Fn(Fn::FSort{"age", Ord::Down}));
}

// ---------------------------------------------------------------------------
// Full document round-trip
// ---------------------------------------------------------------------------

void app_round_trip() {
    App app;
    app.version = 0;
    app.cells.push_back({CellId{"counter"}, Ty(Ty::TInt{}), Val(Val::VInt{0}), std::nullopt});
    app.cells.push_back({CellId{"name"}, Ty(Ty::TStr{}), Val(Val::VStr{"valoric"}), std::nullopt});
    app.root = Node{NodeId{"root"},
                    NodeKind(NodeKind::NStack{Dir::DV, SpaceRank::Between, {}}),
                    Style{}, Role::RBody};

    std::string json = canonicalize(app);
    App back = deserialize(json);

    CHECK(back.version == app.version);
    CHECK(back.cells.size() == app.cells.size());
    CHECK(back.cells[0].id == app.cells[0].id);
    CHECK(back.cells[0].type == app.cells[0].type);
    CHECK(back.cells[0].init == app.cells[0].init);
    CHECK(back.cells[1].id == app.cells[1].id);
    CHECK(back.root.id == app.root.id);
}

void canonical_deterministic() {
    // The same App serializes to the same bytes every time.
    App app;
    app.version = 0;
    app.cells.push_back({CellId{"a"}, Ty(Ty::TInt{}), Val(Val::VInt{1}), std::nullopt});
    app.cells.push_back({CellId{"b"}, Ty(Ty::TStr{}), Val(Val::VStr{"hi"}), std::nullopt});
    app.root = Node{NodeId{"root"}, NodeKind(NodeKind::NStack{Dir::DH, SpaceRank::Within, {}}), Style{}, Role::RBody};
    auto s1 = canonicalize(app);
    auto s2 = canonicalize(app);
    CHECK(s1 == s2);
}

int main() {
    json_primitives();
    json_arrays();
    json_objects_sorted();
    json_round_trip();
    json_float_refused();
    val_round_trip();
    ty_round_trip();
    expr_round_trip();
    fn_round_trip();
    app_round_trip();
    canonical_deterministic();
    if (failures) { std::cerr << failures << " canonical test(s) failed\n"; return 1; }
    std::cout << "all canonical tests passed\n";
    return 0;
}
