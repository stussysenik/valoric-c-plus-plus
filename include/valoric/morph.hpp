// morph.hpp — the cell survival policy across regenerations.
//
// Faithful port of valoric/kernel/eval/Morph.hx (survive/Fate). What a new
// generation did to the previous generation's cells. Every cell id in either
// document lands in exactly one list, so the four lists partition the union —
// which is what makes the record assertable rather than advisory.
//
// A second generation reshapes a running app without costing the user the work
// already done. The policy is one pure function over two documents. Nothing
// here coerces a value: a cell whose type changed is a different cell wearing
// an old name, so it opens at init.
//
// This is the kernel half of morph. The runtime half (mount/remount, which
// writes kept values back into a fresh evaluator) lives in the served page and
// is emitted by the targets; the policy they execute is defined here.

#pragma once

#include "ir.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace valoric {

// The four fates partition the union of cell ids across two documents.
struct Fate {
    std::vector<CellId> kept;    // id in both, type equal — value carried
    std::vector<CellId> added;   // new only — opens at init
    std::vector<CellId> gone;    // old only — dropped with the document
    std::vector<CellId> retyped; // id in both, type changed — back to init
};

// The whole survival policy, and no I/O. Identity is the cell id; sameness is
// eq_ty (structural — a record whose fields are declared in another order is
// the same type, so its value survives).
inline Fate morph_survive(const App& was, const App& next) {
    std::unordered_map<std::string, Ty> was_ty;
    for (const auto& c : was.cells) was_ty[c.id.value] = c.type;

    Fate fate;
    std::unordered_set<std::string> here;
    for (const auto& c : next.cells) {
        here.insert(c.id.value);
        auto it = was_ty.find(c.id.value);
        if (it == was_ty.end()) {
            fate.added.push_back(c.id);
        } else if (eq_ty(it->second, c.type)) {
            fate.kept.push_back(c.id);
        } else {
            fate.retyped.push_back(c.id);
        }
    }
    for (const auto& c : was.cells) {
        if (!here.count(c.id.value)) fate.gone.push_back(c.id);
    }
    return fate;
}

// True when every cell survives with its type unchanged — the common case for
// a cosmetic regeneration that adds no logic.
inline bool morph_stable(const Fate& f) {
    return f.added.empty() && f.gone.empty() && f.retyped.empty();
}

// Human-readable summary of a fate, for the status strip / inspector.
inline std::string morph_fate_str(const Fate& f) {
    std::string out;
    out += std::to_string(f.kept.size()) + " kept";
    if (!f.added.empty()) out += ", " + std::to_string(f.added.size()) + " added";
    if (!f.gone.empty()) out += ", " + std::to_string(f.gone.size()) + " gone";
    if (!f.retyped.empty()) out += ", " + std::to_string(f.retyped.size()) + " retyped";
    return out;
}

} // namespace valoric
