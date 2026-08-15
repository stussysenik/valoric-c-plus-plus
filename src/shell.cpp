// shell.cpp — minimal CLI proving the kernel is usable end-to-end.
// Builds a tiny IR document, type-checks a lambda, applies it, evaluates an
// expression against a cell map, and prints the results. The full emit/gen/
// registry commands land in later increments; this is the link-test seam that
// gets the CMake build green against the header-only kernel.
#include <valoric/ir.hpp>

#include <cassert>
#include <iostream>
#include <unordered_map>

using namespace valoric;

static int fail_usage(const char* argv0) {
    std::cerr << "usage: " << argv0 << " <demo>\n"
              << "  demo — run the kernel smoke demo (build IR, check, apply, eval)\n";
    return 1;
}

static int run_demo() {
    // A cell holding an int, and an expression that reads it and adds 10.
    CellId counter{"counter"};
    std::unordered_map<CellId, Val> cells;
    cells[counter] = Val(Val::VInt{7});

    // Expr: counter + 10  (XBin over XCell and XLit)
    auto lhs = std::make_shared<Expr>(Expr::XCell{counter});
    auto rhs = std::make_shared<Expr>(Expr::XLit{Val(Val::VInt{10})});
    Expr sum(Expr::XBin{Bin::BAdd, std::move(lhs), std::move(rhs)});

    Val got = eval(sum, cells, {});
    std::cout << "eval (counter{7} + 10) = "
              << std::get<Val::VInt>(got.data).value << "\n";
    assert(got == Val(Val::VInt{17}));

    // Lambda: upper :: str -> str, applied to "valoric".
    Fn upper(Fn::FUpper{});
    auto cr = check(upper, Ty(Ty::TStr{}));
    std::cout << "check upper(str) -> " << (cr.ok ? ty_name(cr.type) : "REFUSED") << "\n";
    assert(cr.ok);
    Val up = apply(upper, Val(Val::VStr{"valoric"}));
    std::cout << "apply upper(\"valoric\") = "
              << std::get<Val::VStr>(up.data).value << "\n";
    assert(up == Val(Val::VStr{"VALORIC"}));

    // Lambda: count :: list -> int.
    Fn count(Fn::FCount{});
    Ty list_int{Ty::TList{std::make_shared<Ty>(Ty(Ty::TInt{}))}};
    auto cr2 = check(count, list_int);
    std::cout << "check count(list<int>) -> " << (cr2.ok ? ty_name(cr2.type) : "REFUSED") << "\n";
    assert(cr2.ok);

    std::cout << "kernel demo OK\n";
    return 0;
}

int main(int argc, char** argv) {
    if (argc != 2) return fail_usage(argv[0]);
    std::string cmd = argv[1];
    if (cmd == "demo") return run_demo();
    return fail_usage(argv[0]);
}
