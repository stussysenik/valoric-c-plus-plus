// sect.hpp — document sections. One document joined into another.
//
// Faithful port of valoric/kernel/ir/Sect.hx. Pure over two documents and an
// index: the result is a document or a named refusal, never a throw and never
// a partially merged App, so every intermediate state of a page under
// construction is a value a face can render.
//
// A page is built by welding section documents (hero, feat, hours, foot) into
// a host. The host names the clock while it has one; section clocks survive
// only into a host without one. Cell and node id collisions are refused, never
// renamed — a rename breaks the person's own names.

#pragma once

#include "ir.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace valoric {

// The sequence sections take on a page. Bare section names, so one declaration
// serves the corpus read, the shell and every target.
inline const std::vector<std::string> SECT_RANK = {"hero", "feat", "hours", "foot"};

// The declared sequence first, in the sequence it states, then whatever the
// caller holds that it does not name. A name outside the known set ranks after
// the declared ones rather than dropped.
inline std::vector<std::string> sect_rank(const std::vector<std::string>& all,
                                            const std::vector<std::string>& order) {
    std::vector<std::string> out;
    std::unordered_set<std::string> seen;
    for (const auto& n : order) {
        if (std::find(all.begin(), all.end(), n) != all.end() && !seen.count(n)) {
            out.push_back(n);
            seen.insert(n);
        }
    }
    for (const auto& n : all) {
        if (!seen.count(n)) {
            out.push_back(n);
            seen.insert(n);
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Collision detection. A name in both documents is refused, never renamed.
// ---------------------------------------------------------------------------

struct SectRefusal {
    std::string what; // "cell" | "node" | "edge dst"
    std::string id;
};

inline std::vector<std::string> sect_node_ids(const NodeKind& k); // fwd

inline std::vector<std::string> sect_walk_ids(const NodeKind& k) {
    std::vector<std::string> out;
    std::visit([&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, NodeKind::NStack> ||
                      std::is_same_v<T, NodeKind::NEach> ||
                      std::is_same_v<T, NodeKind::NGrid> ||
                      std::is_same_v<T, NodeKind::NScreen>) {
            for (const auto& e : v.children) {
                out.push_back(e.id.value);
                auto sub = sect_node_ids(*e.kind);
                out.insert(out.end(), sub.begin(), sub.end());
            }
        }
    }, k.data);
    return out;
}

inline std::vector<std::string> sect_node_ids(const NodeKind& k) {
    // Returns the full list of node ids (root handled by caller).
    return sect_walk_ids(k);
}

// Returns a refusal if host and guest share any cell id, node id, or edge dst.
inline std::optional<SectRefusal> sect_collision(const App& host, const App& guest) {
    std::unordered_set<std::string> cells;
    for (const auto& c : host.cells) cells.insert(c.id.value);
    for (const auto& c : guest.cells)
        if (cells.count(c.id.value)) return SectRefusal{"cell", c.id.value};

    std::unordered_set<std::string> nodes;
    // Host root + descendants.
    nodes.insert(host.root.id.value);
    for (const auto& id : sect_walk_ids(host.root.kind)) nodes.insert(id);
    // Guest root + descendants.
    if (nodes.count(guest.root.id.value)) return SectRefusal{"node", guest.root.id.value};
    for (const auto& id : sect_walk_ids(guest.root.kind))
        if (nodes.count(id)) return SectRefusal{"node", id};

    std::unordered_set<std::string> dsts;
    for (const auto& e : host.edges) dsts.insert(e.destination.value);
    for (const auto& e : guest.edges)
        if (dsts.count(e.destination.value)) return SectRefusal{"edge dst", e.destination.value};

    return std::nullopt;
}

// ---------------------------------------------------------------------------
// Welding. Cells and edges union, host first. The guest root becomes one child
// of the host root at a clamped index.
// ---------------------------------------------------------------------------

struct SectResult {
    bool ok;
    App app;            // valid only when ok
    SectRefusal refusal; // valid only when !ok
    static SectResult Good(App a) { return {true, std::move(a), {}}; }
    static SectResult Bad(SectRefusal r) { return {false, App{}, std::move(r)}; }
};

// Forward: sect_insert delegates to sect_place for the fractional positioning.
inline std::vector<ChildEntry> sect_place(std::vector<ChildEntry> kids,
                                           const ChildEntry& e, int64_t at);

// Insert a ChildEntry into a container NodeKind at a clamped index.
// Returns nullptr when the kind carries no children (a leaf).
inline std::optional<NodeKind> sect_insert(const NodeKind& k, const ChildEntry& e, int64_t at) {
    return std::visit([&](const auto& v) -> std::optional<NodeKind> {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, NodeKind::NStack>) {
            auto kids = sect_place(v.children, e, at);
            return NodeKind{NodeKind::NStack{v.dir, v.rank, std::move(kids)}};
        } else if constexpr (std::is_same_v<T, NodeKind::NGrid>) {
            auto kids = sect_place(v.children, e, at);
            return NodeKind{NodeKind::NGrid{v.cols, v.rank, std::move(kids)}};
        } else if constexpr (std::is_same_v<T, NodeKind::NEach>) {
            auto kids = sect_place(v.children, e, at);
            return NodeKind{NodeKind::NEach{v.cell, std::move(kids)}};
        } else if constexpr (std::is_same_v<T, NodeKind::NScreen>) {
            auto kids = sect_place(v.children, e, at);
            return NodeKind{NodeKind::NScreen{v.cell, std::move(kids)}};
        } else {
            return std::nullopt; // leaf: nowhere to hold a section
        }
    }, k.data);
}

// Place a ChildEntry among existing kids at a clamped index, assigning it a
// fractional position between its neighbours. When the midpoint comes back an
// endpoint the digits between them are spent and the whole parent is respread.
inline std::vector<ChildEntry> sect_place(std::vector<ChildEntry> kids,
                                           const ChildEntry& e, int64_t at) {
    std::sort(kids.begin(), kids.end(),
              [](const ChildEntry& a, const ChildEntry& b) { return a.pos < b.pos; });
    size_t i = at < 0 ? 0 : (static_cast<size_t>(at) > kids.size() ? kids.size() : static_cast<size_t>(at));
    kids.insert(kids.begin() + static_cast<ptrdiff_t>(i), e);

    std::string prev = i > 0 ? kids[i - 1].pos : "";
    std::string next = i + 1 < kids.size() ? kids[i + 1].pos : "";
    std::string pos = pos_mid(prev, next);
    if (pos != prev && (next.empty() || pos < next)) {
        kids[i].pos = pos;
        return kids;
    }
    // Midpoint was spent: respread the whole parent evenly.
    auto even = pos_spread(kids.size());
    for (size_t j = 0; j < kids.size(); ++j) kids[j].pos = even[j];
    return kids;
}

// Weld guest into host at index `at` within the host's root. Returns a refusal
// on id collision, or the merged document.
inline SectResult sect_weld(const App& host, const App& guest, int64_t at) {
    if (auto col = sect_collision(host, guest)) return SectResult::Bad(*col);

    App out = copy_app(host);
    for (const auto& c : guest.cells) out.cells.push_back(c);
    for (const auto& e : guest.edges) out.edges.push_back(e);

    ChildEntry guest_entry;
    guest_entry.id = guest.root.id;
    guest_entry.kind = clone_subtree(guest.root.kind, out.child_kinds);
    guest_entry.style = guest.root.style;
    guest_entry.role = guest.root.role;

    auto inserted = sect_insert(out.root.kind, guest_entry, at);
    if (!inserted) {
        return SectResult::Bad(SectRefusal{"node", "host root \"" + out.root.id.value + "\" holds no kids"});
    }
    out.root.kind = std::move(*inserted);

    // The host names the clock while it has one; a section's clock survives
    // only into a host without one.
    if (!out.clock) out.clock = guest.clock;

    return SectResult::Good(std::move(out));
}

} // namespace valoric
