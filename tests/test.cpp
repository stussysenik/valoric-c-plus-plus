// test.cpp — behavior parity against the Rust kernel.
#include <valoric/ir.hpp>

#include <cassert>
#include <iostream>
#include <unordered_map>

using namespace valoric;

int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

void read_int_parity() {
    CHECK(read_int("0") == 0);
    CHECK(read_int("42") == 42);
    CHECK(read_int("-7") == -7);
    CHECK(read_int("") == 0);
    CHECK(read_int("-") == 0);
    CHECK(read_int("abc") == 0);
    CHECK(read_int("0x10") == 0);
    CHECK(read_int(" 5") == 0);
    CHECK(read_int("5 ") == 0);
}

void clamp_saturates() {
    CHECK(clamp(2147483647.0) == INT_MAX);
    CHECK(clamp(2147483648.0) == INT_MAX);
    CHECK(clamp(-2147483648.0) == INT_MIN);
    CHECK(clamp(-2147483649.0) == INT_MIN);
    CHECK(clamp(5.0) == 5);
}

void arithmetic_saturates() {
    Val a = Val(Val::VInt{INT_MAX}), b = Val(Val::VInt{2});
    CHECK(bin_op(Bin::BMul, a, b) == Val(Val::VInt{INT_MAX}));
    CHECK(bin_op(Bin::BAdd, a, b) == Val(Val::VInt{INT_MAX}));
    Val neg = Val(Val::VInt{INT_MIN});
    CHECK(bin_op(Bin::BSub, neg, b) == Val(Val::VInt{INT_MIN}));
    CHECK(bin_op(Bin::BDiv, a, Val(Val::VInt{0})) == Val(Val::VInt{0}));
    CHECK(bin_op(Bin::BMod, a, Val(Val::VInt{0})) == Val(Val::VInt{0}));
}

void string_concat_is_add() {
    CHECK(bin_op(Bin::BAdd, Val(Val::VStr{"a"}), Val(Val::VStr{"b"})) == Val(Val::VStr{"ab"}));
}

void apply_lambdas() {
    CHECK(apply(Fn(Fn::FUpper{}), Val(Val::VStr{"x"})) == Val(Val::VStr{"X"}));
    CHECK(apply(Fn(Fn::FShowInt{}), Val(Val::VInt{7})) == Val(Val::VStr{"7"}));
    CHECK(apply(Fn(Fn::FReadInt{}), Val(Val::VStr{"9"})) == Val(Val::VInt{9}));
    CHECK(apply(Fn(Fn::FCount{}), Val(Val::VList{Ty(Ty::TInt{}), {Val(Val::VInt{1}), Val(Val::VInt{2})}})) == Val(Val::VInt{2}));
}

void sort_is_stable_total() {
    auto rec = [](int64_t v) {
        return Val(Val::VRec{{{"ignored", Val(Val::VInt{v})}}});
    };
    std::vector<Val> items = {rec(3), rec(1), rec(3), rec(1)};
    sort_items(items, "ignored", Ord::Up);
    auto g0 = field_of(items[0], "ignored"), g1 = field_of(items[1], "ignored");
    auto g2 = field_of(items[2], "ignored"), g3 = field_of(items[3], "ignored");
    CHECK(cmp_val(g0 ? &*g0 : nullptr, g1 ? &*g1 : nullptr) <= 0);
    CHECK(cmp_val(g2 ? &*g2 : nullptr, g3 ? &*g3 : nullptr) <= 0);
    CHECK(cmp_val(g1 ? &*g1 : nullptr, g2 ? &*g2 : nullptr) <= 0);
}

void check_refuses_ill_typed() {
    auto c1 = check(Fn(Fn::FCount{}), Ty(Ty::TInt{}));
    CHECK(!c1.ok);
    auto c2 = check(Fn(Fn::FCount{}), Ty(Ty::TList{std::make_shared<Ty>(Ty(Ty::TInt{}))}));
    CHECK(c2.ok);
    auto c3 = check(Fn(Fn::FProject{"x"}), Ty(Ty::TList{std::make_shared<Ty>(Ty(Ty::TInt{}))}));
    CHECK(!c3.ok);
}

void eq_val_structural() {
    Val a = Val(Val::VList{Ty(Ty::TInt{}), {Val(Val::VInt{1}), Val(Val::VInt{2})}});
    Val b = Val(Val::VList{Ty(Ty::TInt{}), {Val(Val::VInt{1}), Val(Val::VInt{2})}});
    Val c = Val(Val::VList{Ty(Ty::TInt{}), {Val(Val::VInt{2}), Val(Val::VInt{1})}});
    CHECK(eq_val(a, b));
    CHECK(!eq_val(a, c));
}

int main() {
    read_int_parity();
    clamp_saturates();
    arithmetic_saturates();
    string_concat_is_add();
    apply_lambdas();
    sort_is_stable_total();
    check_refuses_ill_typed();
    eq_val_structural();
    if (failures) { std::cerr << failures << " test(s) failed\n"; return 1; }
    std::cout << "all tests passed\n";
    return 0;
}
