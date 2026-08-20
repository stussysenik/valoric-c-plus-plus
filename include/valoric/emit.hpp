// emit.hpp — the emit seam. The Target abstract class + the exhaustive walk.
//
// This is the architectural heart of the multi-platform claim. A Target is one
// output format (HTML, React, SwiftUI, Flutter, ...). Container nodes have an
// enter/leave pair (emitted before and after their children); leaf nodes have
// a single emit method. The walk emit_node() visits every node in the IR and
// dispatches to the Target. Adding a NodeKind variant breaks every Target at
// compile time — the walk is exhaustive by construction.
//
// A Target does NOT own the walk. It only answers "given this node, emit this
// fragment." The walk owns traversal order, indentation, child recursion.

#pragma once

#include "ir.hpp"

#include <cstdint>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace valoric {

// ---------------------------------------------------------------------------
// Emission context — shared read-only state a Target consults during the walk.
// ---------------------------------------------------------------------------

struct EmitContext {
    const App& app;
    const std::unordered_map<CellId, Val>& cells;
    int indent = 0;
};

// ---------------------------------------------------------------------------
// Target — one output format. Subclass and override.
//
// Containers: enter_* before children, leave_* after children.
// Leaves:     emit_* once.
// Action:     emit_action returns a target-specific action binding string.
// ---------------------------------------------------------------------------

class Target {
public:
    virtual ~Target() = default;

    // --- Document ---
    virtual void begin_document(const EmitContext& ctx) {}
    virtual void end_document() {}

    // --- Container NodeKind variants (enter/leave pairs) ---
    virtual void enter_stack(const EmitContext& ctx, const Node& node,
                             const NodeKind::NStack& stack) {}
    virtual void leave_stack(const EmitContext& ctx, const Node& node,
                             const NodeKind::NStack& stack) {}

    virtual void enter_each(const EmitContext& ctx, const Node& node,
                            const NodeKind::NEach& each) {}
    virtual void leave_each(const EmitContext& ctx, const Node& node,
                            const NodeKind::NEach& each) {}

    virtual void enter_grid(const EmitContext& ctx, const Node& node,
                            const NodeKind::NGrid& grid) {}
    virtual void leave_grid(const EmitContext& ctx, const Node& node,
                            const NodeKind::NGrid& grid) {}

    virtual void enter_screen(const EmitContext& ctx, const Node& node,
                              const NodeKind::NScreen& screen) {}
    virtual void leave_screen(const EmitContext& ctx, const Node& node,
                              const NodeKind::NScreen& screen) {}

    // --- Leaf NodeKind variants (single emit) ---
    virtual void emit_text(const EmitContext& ctx, const Node& node,
                           const NodeKind::NText& text) {}
    virtual void emit_button(const EmitContext& ctx, const Node& node,
                             const NodeKind::NButton& button) {}
    virtual void emit_input(const EmitContext& ctx, const Node& node,
                            const NodeKind::NInput& input) {}
    virtual void emit_img(const EmitContext& ctx, const Node& node,
                          const NodeKind::NImg& img) {}
    virtual void emit_checkout(const EmitContext& ctx, const Node& node,
                               const NodeKind::NCheckout& checkout) {}

    // --- ActionData (returns a target-specific binding, e.g. onclick=""") ---
    virtual std::string emit_action(const EmitContext& ctx, const ActionData& action) {
        return "/* action */";
    }

    // --- Multi-file output (Next.js project, etc.) ---
    // Returns additional files to write alongside the main output. Default: none.
    // The first entry's path is the main file; subsequent entries are supporting
    // files (layout, manifest, ...) written relative to the output directory.
    virtual std::vector<std::pair<std::string, std::string>> files() const { return {}; }

    // --- Utilities ---
    virtual std::string indent_str(const EmitContext& ctx) {
        return std::string(ctx.indent * 2, ' ');
    }
};

// ---------------------------------------------------------------------------
// The walk. Exhaustive over NodeKind by construction. enter/leave wrap the
// recursion for container nodes; leaves are a single call.
// ---------------------------------------------------------------------------

inline void emit_node(Target& target, const EmitContext& ctx, const Node& node) {
    std::visit([&](const auto& kind) {
        using T = std::decay_t<decltype(kind)>;
        if constexpr (std::is_same_v<T, NodeKind::NStack>) {
            target.enter_stack(ctx, node, kind);
            for (const auto& child : kind.children) {
                Node child_node{child.id, child.kind ? *child.kind : NodeKind(), child.style, child.role};
                EmitContext child_ctx{ctx.app, ctx.cells, ctx.indent + 1};
                emit_node(target, child_ctx, child_node);
            }
            target.leave_stack(ctx, node, kind);
        } else if constexpr (std::is_same_v<T, NodeKind::NEach>) {
            target.enter_each(ctx, node, kind);
            for (const auto& child : kind.children) {
                Node child_node{child.id, child.kind ? *child.kind : NodeKind(), child.style, child.role};
                EmitContext child_ctx{ctx.app, ctx.cells, ctx.indent + 1};
                emit_node(target, child_ctx, child_node);
            }
            target.leave_each(ctx, node, kind);
        } else if constexpr (std::is_same_v<T, NodeKind::NGrid>) {
            target.enter_grid(ctx, node, kind);
            for (const auto& child : kind.children) {
                Node child_node{child.id, child.kind ? *child.kind : NodeKind(), child.style, child.role};
                EmitContext child_ctx{ctx.app, ctx.cells, ctx.indent + 1};
                emit_node(target, child_ctx, child_node);
            }
            target.leave_grid(ctx, node, kind);
        } else if constexpr (std::is_same_v<T, NodeKind::NScreen>) {
            target.enter_screen(ctx, node, kind);
            for (const auto& child : kind.children) {
                Node child_node{child.id, child.kind ? *child.kind : NodeKind(), child.style, child.role};
                EmitContext child_ctx{ctx.app, ctx.cells, ctx.indent + 1};
                emit_node(target, child_ctx, child_node);
            }
            target.leave_screen(ctx, node, kind);
        } else if constexpr (std::is_same_v<T, NodeKind::NText>) {
            target.emit_text(ctx, node, kind);
        } else if constexpr (std::is_same_v<T, NodeKind::NButton>) {
            target.emit_button(ctx, node, kind);
        } else if constexpr (std::is_same_v<T, NodeKind::NInput>) {
            target.emit_input(ctx, node, kind);
        } else if constexpr (std::is_same_v<T, NodeKind::NImg>) {
            target.emit_img(ctx, node, kind);
        } else if constexpr (std::is_same_v<T, NodeKind::NCheckout>) {
            target.emit_checkout(ctx, node, kind);
        }
    }, node.kind.data);
}

inline void emit_app(Target& target, const EmitContext& ctx) {
    target.begin_document(ctx);
    emit_node(target, ctx, ctx.app.root);
    target.end_document();
}

// Convenience: build the cell map from the App and walk.
inline void emit_app(Target& target, const App& app) {
    std::unordered_map<CellId, Val> cells;
    for (const auto& c : app.cells) if (c.init) cells[c.id] = *c.init;
    EmitContext ctx{app, cells, 0};
    emit_app(target, ctx);
}

// ---------------------------------------------------------------------------
// StringTarget — a base class for targets that accumulate into a std::string.
// Subclass this for HTML, React, etc. It gives you a buffer, write(),
// writeln(), and str(). It does NOT give you the node methods — those are
// format-specific.
// ---------------------------------------------------------------------------

class StringTarget : public Target {
public:
    virtual ~StringTarget() = default;

    void write(const std::string& s) { buffer_ << s; }
    void writeln(const std::string& s) { buffer_ << s << '\n'; }
    std::string str() const { return buffer_.str(); }

protected:
    std::ostringstream buffer_;
};

} // namespace valoric
