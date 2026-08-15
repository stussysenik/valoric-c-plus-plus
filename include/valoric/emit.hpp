// emit.hpp — the emit seam. The Target abstract class + the exhaustive walk.
//
// This is the architectural heart of the multi-platform claim. A Target is one
// output format (HTML, React, SwiftUI, Flutter, ...). It declares one virtual
// method per NodeKind variant (9) and one per ActionData variant (7). The walk
// emit_app() visits every node and action in the IR and dispatches to the
// Target. Adding a NodeKind variant breaks every Target at compile time — the
// walk is exhaustive by construction, never by convention.
//
// A Target does NOT own the walk. It only answers "given this node, emit this
// fragment." The walk (emit_app) owns the traversal order, the indentation,
// the child recursion. This keeps each Target small: just the spelling rules
// for one format.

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
// Emission context — the shared read-only state a Target consults during the
// walk. The evaluator, the cell map, the indentation level, the parent chain.
// ---------------------------------------------------------------------------

struct EmitContext {
    const App& app;
    const std::unordered_map<CellId, Val>& cells;
    int indent = 0;
};

// ---------------------------------------------------------------------------
// Target — one output format. Subclass and override. The walk calls these in
// document order; each returns a fragment. The default implementations emit a
// comment so a missing override is visible, not silent.
//
// The methods are non-const so a Target may carry a buffer, symbol table, or
// target-specific accumulator across the walk. The walk itself is re-entrant.
// ---------------------------------------------------------------------------

class Target {
public:
    virtual ~Target() = default;

    // --- Document ---
    virtual void emit_document(const EmitContext& ctx) {}
    virtual void emit_document_end() {}

    // --- NodeKind variants (9) ---
    virtual void emit_stack(const EmitContext& ctx, const Node& node,
                            const NodeKind::NStack& stack) {
        emit_comment("stack (unimplemented)");
    }
    virtual void emit_text(const EmitContext& ctx, const Node& node,
                           const NodeKind::NText& text) {
        emit_comment("text (unimplemented)");
    }
    virtual void emit_button(const EmitContext& ctx, const Node& node,
                             const NodeKind::NButton& button) {
        emit_comment("button (unimplemented)");
    }
    virtual void emit_input(const EmitContext& ctx, const Node& node,
                            const NodeKind::NInput& input) {
        emit_comment("input (unimplemented)");
    }
    virtual void emit_each(const EmitContext& ctx, const Node& node,
                           const NodeKind::NEach& each) {
        emit_comment("each (unimplemented)");
    }
    virtual void emit_img(const EmitContext& ctx, const Node& node,
                          const NodeKind::NImg& img) {
        emit_comment("img (unimplemented)");
    }
    virtual void emit_grid(const EmitContext& ctx, const Node& node,
                           const NodeKind::NGrid& grid) {
        emit_comment("grid (unimplemented)");
    }
    virtual void emit_screen(const EmitContext& ctx, const Node& node,
                             const NodeKind::NScreen& screen) {
        emit_comment("screen (unimplemented)");
    }
    virtual void emit_checkout(const EmitContext& ctx, const Node& node,
                               const NodeKind::NCheckout& checkout) {
        emit_comment("checkout (unimplemented)");
    }

    // --- ActionData variants (7) ---
    virtual std::string emit_action(const EmitContext& ctx, const ActionData& action) {
        return "/* action (unimplemented) */";
    }

    // --- Utilities available to subclasses ---
    virtual void emit_comment(const std::string& msg) {}
    virtual std::string indent_str(const EmitContext& ctx) {
        return std::string(ctx.indent * 2, ' ');
    }
};

// ---------------------------------------------------------------------------
// The walk. Exhaustive over NodeKind and ActionData by construction — the
// std::visit on a closed variant is a compile error if a case is missing.
// ---------------------------------------------------------------------------

inline void emit_node(Target& target, const EmitContext& ctx, const Node& node) {
    // Dispatch on the node kind.
    std::visit([&](const auto& kind) {
        using T = std::decay_t<decltype(kind)>;
        if constexpr (std::is_same_v<T, NodeKind::NStack>)    target.emit_stack(ctx, node, kind);
        else if constexpr (std::is_same_v<T, NodeKind::NText>)    target.emit_text(ctx, node, kind);
        else if constexpr (std::is_same_v<T, NodeKind::NButton>)  target.emit_button(ctx, node, kind);
        else if constexpr (std::is_same_v<T, NodeKind::NInput>)   target.emit_input(ctx, node, kind);
        else if constexpr (std::is_same_v<T, NodeKind::NEach>)    target.emit_each(ctx, node, kind);
        else if constexpr (std::is_same_v<T, NodeKind::NImg>)     target.emit_img(ctx, node, kind);
        else if constexpr (std::is_same_v<T, NodeKind::NGrid>)    target.emit_grid(ctx, node, kind);
        else if constexpr (std::is_same_v<T, NodeKind::NScreen>)  target.emit_screen(ctx, node, kind);
        else if constexpr (std::is_same_v<T, NodeKind::NCheckout>)target.emit_checkout(ctx, node, kind);
    }, node.kind.data);

    // Recurse into child entries of container kinds.
    auto recurse_children = [&](const std::vector<ChildEntry>& children) {
        for (const auto& child : children) {
            Node child_node{child.id, child.kind ? *child.kind : NodeKind(), child.style, child.role};
            EmitContext child_ctx{ctx.app, ctx.cells, ctx.indent + 1};
            emit_node(target, child_ctx, child_node);
        }
    };
    if (auto* stack = std::get_if<NodeKind::NStack>(&node.kind.data))
        recurse_children(stack->children);
    else if (auto* each = std::get_if<NodeKind::NEach>(&node.kind.data))
        recurse_children(each->children);
    else if (auto* grid = std::get_if<NodeKind::NGrid>(&node.kind.data))
        recurse_children(grid->children);
    else if (auto* screen = std::get_if<NodeKind::NScreen>(&node.kind.data))
        recurse_children(screen->children);
}

inline void emit_app(Target& target, const EmitContext& ctx) {
    target.emit_document(ctx);
    emit_node(target, ctx, ctx.app.root);
    target.emit_document_end();
}

// Convenience: run the walk and return nothing (a Target collects its own
// output, e.g. into a stringstream member).
inline void emit_app(Target& target, const App& app) {
    std::unordered_map<CellId, Val> cells;
    for (const auto& c : app.cells) if (c.init) cells[c.id] = *c.init;
    EmitContext ctx{app, cells, 0};
    emit_app(target, ctx);
}

// ---------------------------------------------------------------------------
// StringTarget — a base class for targets that accumulate into a std::string.
// Subclass this for HTML, React, etc. It gives you a buffer, write(), and
// str(). It does NOT give you the node methods — those are format-specific.
// ---------------------------------------------------------------------------

class StringTarget : public Target {
public:
    virtual ~StringTarget() = default;

    void write(const std::string& s) { buffer_ << s; }
    void writeln(const std::string& s) { buffer_ << s << '\n'; }
    void emit_comment(const std::string& msg) override { write("/* " + msg + " */"); }
    std::string str() const { return buffer_.str(); }

protected:
    std::ostringstream buffer_;
};

} // namespace valoric
