// targets/react.hpp — the React/JSX output target.
//
// Emits a single functional React component (export function App()) that
// returns JSX directly. Each Cell in the IR becomes a useState hook; each
// Action becomes an inline JS expression (setCounter(counter + 1),
// setName("world"), setFlag(!flag), ...). The same closed design-token
// algebra the HTML target uses is rendered here as JSX inline-style objects
// (camelCase keys, resolved token values) — no inline pixel literals, no
// random CSS strings.
//
// Key differences from the HTML target:
//   - className="" instead of class=""
//   - style={{camelCase:'value'}} instead of style="css:string"
//   - Actions become JS expressions, not valoric_* function calls
//   - The component returns JSX directly (return <div>...</div>)

#pragma once

#include "../emit.hpp"
#include "../targets/html.hpp"

#include <cctype>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace valoric::targets {

// ---------------------------------------------------------------------------
// ReactTarget — emits a functional React component returning JSX.
// ---------------------------------------------------------------------------

class ReactTarget : public StringTarget {
public:
    std::string str() const { return buffer_.str(); }

    void begin_document(const EmitContext& ctx) override {
        // Only pull in useState when the document actually has state.
        if (!ctx.app.cells.empty())
            writeln("import { useState } from 'react';");
        writeln("");
        writeln("export function App() {");
        for (const auto& cell : ctx.app.cells) {
            std::string name = camelCase(cell.id.value);
            std::string setter = "set" + capitalize(name);
            std::string init = cell.init ? val_to_js(*cell.init) : default_for_ty(cell.type);
            writeln("  const [" + name + ", " + setter + "] = useState(" + init + ");");
        }
        writeln("  return (");
    }

    void end_document() override {
        writeln("  );");
        writeln("}");
    }

    // --- Containers ---
    void enter_stack(const EmitContext& ctx, const Node& node, const NodeKind::NStack& stack) override {
        std::string cls = class_for(node);
        std::string dir = stack.dir == Dir::DH ? "row" : "column";
        std::vector<std::string> props;
        props.push_back("display:'flex'");
        props.push_back("flexDirection:'" + dir + "'");
        props.push_back("gap:'" + std::string(rank_css(stack.rank)) + "'");
        auto sp = style_props(node.style);
        props.insert(props.end(), sp.begin(), sp.end());
        writeln(ind(ctx) + "<div className=\"" + cls + "\"" + style_attr(props) + ">");
    }
    void leave_stack(const EmitContext& ctx, const Node&, const NodeKind::NStack&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_each(const EmitContext& ctx, const Node& node, const NodeKind::NEach& each) override {
        std::string cls = class_for(node);
        std::vector<std::string> props;
        props.push_back("display:'flex'");
        props.push_back("flexDirection:'column'");
        auto sp = style_props(node.style);
        props.insert(props.end(), sp.begin(), sp.end());
        writeln(ind(ctx) + "<div className=\"" + cls + "\" data-each=\"" +
                escape_attr(each.cell.value) + "\"" + style_attr(props) + ">");
    }
    void leave_each(const EmitContext& ctx, const Node&, const NodeKind::NEach&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_grid(const EmitContext& ctx, const Node& node, const NodeKind::NGrid& grid) override {
        std::string cls = class_for(node);
        int cols = grid.cols == Cols::C2 ? 2 : grid.cols == Cols::C3 ? 3 : grid.cols == Cols::C4 ? 4 : 6;
        std::vector<std::string> props;
        props.push_back("display:'grid'");
        props.push_back("gridTemplateColumns:'repeat(" + std::to_string(cols) + ",1fr)'");
        auto sp = style_props(node.style);
        props.insert(props.end(), sp.begin(), sp.end());
        writeln(ind(ctx) + "<div className=\"" + cls + "\"" + style_attr(props) + ">");
    }
    void leave_grid(const EmitContext& ctx, const Node&, const NodeKind::NGrid&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_screen(const EmitContext& ctx, const Node& node, const NodeKind::NScreen& screen) override {
        std::string cls = class_for(node);
        std::vector<std::string> props;
        props.push_back("display:'flex'");
        props.push_back("flexDirection:'column'");
        auto sp = style_props(node.style);
        props.insert(props.end(), sp.begin(), sp.end());
        writeln(ind(ctx) + "<main className=\"" + cls + "\" data-screen=\"" +
                escape_attr(screen.cell.value) + "\"" + style_attr(props) + ">");
    }
    void leave_screen(const EmitContext& ctx, const Node&, const NodeKind::NScreen&) override {
        writeln(ind(ctx) + "</main>");
    }

    // --- Leaves ---
    void emit_text(const EmitContext& ctx, const Node& node, const NodeKind::NText& text) override {
        std::string cls = class_for(node);
        auto sp = style_props(node.style);
        writeln(ind(ctx) + "<span className=\"" + cls + "\"" + style_attr(sp) + ">" +
                escape_jsx(text.text) + "</span>");
    }

    void emit_button(const EmitContext& ctx, const Node& node, const NodeKind::NButton& button) override {
        std::string cls = class_for(node);
        auto sp = style_props(node.style);
        std::string action = emit_action(ctx, button.action);
        std::string onclick = action.empty() ? "" : " onClick={() => " + action + "}";
        writeln(ind(ctx) + "<button className=\"" + cls + "\"" + style_attr(sp) + onclick + ">" +
                escape_jsx(button.label) + "</button>");
    }

    void emit_input(const EmitContext& ctx, const Node& node, const NodeKind::NInput& input) override {
        std::string cls = class_for(node);
        auto sp = style_props(node.style);
        std::string name = camelCase(input.cell.value);
        std::string setter = "set" + capitalize(name);
        writeln(ind(ctx) + "<label className=\"" + cls + "\"" + style_attr(sp) + ">");
        writeln(ind(ctx) + "  <input value={" + name + "} onChange={(e) => " + setter +
                "(e.target.value)} placeholder=\"" + escape_attr(input.label) + "\"/>");
        writeln(ind(ctx) + "</label>");
    }

    void emit_img(const EmitContext& ctx, const Node& node, const NodeKind::NImg& img) override {
        std::string cls = class_for(node);
        auto sp = style_props(node.style);
        writeln(ind(ctx) + "<img className=\"" + cls + "\" src=\"" + escape_attr(img.src) +
                "\" alt=\"" + escape_attr(img.alt) + "\"" + style_attr(sp) + "/>");
    }

    void emit_checkout(const EmitContext& ctx, const Node& node, const NodeKind::NCheckout& checkout) override {
        std::string cls = class_for(node);
        auto sp = style_props(node.style);
        std::string action = emit_action(ctx, ActionData(ActionData::AIncr{checkout.cell}));
        std::string onclick = action.empty() ? "" : " onClick={() => " + action + "}";
        writeln(ind(ctx) + "<button className=\"" + cls + "\"" + style_attr(sp) + onclick + ">" +
                escape_jsx(checkout.label) + "</button>");
    }

    // --- Actions -> JS expressions ---
    // Returns the inline expression for an action, or "" for actions that have
    // no meaningful single-expression binding (AAppend, ADrop, APatch, AMove).
    std::string emit_action(const EmitContext& /*ctx*/, const ActionData& action) override {
        return std::visit([&](const auto& v) -> std::string {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, ActionData::AIncr>) {
                std::string name = camelCase(v.cell.value);
                std::string setter = "set" + capitalize(name);
                return setter + "(" + name + " + 1)";
            } else if constexpr (std::is_same_v<T, ActionData::ASet>) {
                std::string name = camelCase(v.cell.value);
                std::string setter = "set" + capitalize(name);
                return setter + "(" + val_to_js(v.value) + ")";
            } else if constexpr (std::is_same_v<T, ActionData::AToggle>) {
                std::string name = camelCase(v.path.root.value);
                std::string setter = "set" + capitalize(name);
                return setter + "(!" + name + ")";
            } else {
                return "";
            }
        }, action.data);
    }

private:
    // Indentation. The root node (ctx.indent == 0) sits inside the function
    // body (level 1) and the return paren (level 2), so we offset by 2.
    static std::string ind(const EmitContext& ctx) {
        return std::string((ctx.indent + 2) * 2, ' ');
    }

    // Convert a hyphenated id ("my-count") to camelCase ("myCount") for use as
    // a JS variable name. Cell ids are [a-z][a-z0-9-]{0,63}.
    static std::string camelCase(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        bool up = false;
        for (char c : s) {
            if (c == '-') {
                up = true;
            } else if (up) {
                out += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                up = false;
            } else {
                out += c;
            }
        }
        return out;
    }

    static std::string capitalize(const std::string& s) {
        if (s.empty()) return s;
        std::string out = s;
        out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
        return out;
    }

    // --- Style: closed token algebra -> JSX inline-style object props ---
    // Each entry is a "key:value" pair ready to be joined inside {{ ... }}.
    static std::vector<std::string> style_props(const Style& s) {
        std::vector<std::string> p;
        if (s.align)   p.push_back("textAlign:'" + std::string(align_name(*s.align)) + "'");
        if (s.bg)      p.push_back("background:'" + paint_css(*s.bg) + "'");
        if (s.fg)      p.push_back("color:'" + paint_css(*s.fg) + "'");
        if (s.border)  p.push_back("border:'1px solid " + paint_css(s.border->p) + "'");
        if (s.family)  p.push_back("fontFamily:'" + std::string(family_css(*s.family)) + "'");
        if (s.weight)  p.push_back("fontWeight:'" + std::string(weight_css(*s.weight)) + "'");
        if (s.step)    p.push_back("fontSize:'" + std::string(step_css(*s.step)) + "'");
        if (s.radius)  p.push_back("borderRadius:'" + std::string(radius_css(*s.radius)) + "'");
        if (s.pad)     p.push_back("padding:'" + std::string(rank_css(*s.pad)) + "'");
        if (s.measure) p.push_back("maxWidth:'" + std::string(measure_css(*s.measure)) + "'");
        return p;
    }

    static std::string style_attr(const std::vector<std::string>& props) {
        if (props.empty()) return "";
        std::string s = " style={{";
        for (size_t i = 0; i < props.size(); ++i) {
            if (i) s += ",";
            s += props[i];
        }
        s += "}}";
        return s;
    }

    // --- class_for (mirrors the HTML target) ---
    static std::string class_for(const Node& node) {
        std::string c = "v-role-";
        c += node.role == Role::RHead ? "head" :
             node.role == Role::RSub ? "sub" :
             node.role == Role::RBody ? "body" :
             node.role == Role::RNote ? "note" :
             node.role == Role::RNav ? "nav" :
             node.role == Role::RItem ? "item" :
             node.role == Role::RMedia ? "media" :
             node.role == Role::RVal ? "val" : "none";
        if (node.style.step) c += " v-size-" + std::string(step_name(*node.style.step));
        return c;
    }

    static std::string val_to_js(const Val& v) {
        return std::visit([](const auto& x) -> std::string {
            using T = std::decay_t<decltype(x)>;
            if constexpr (std::is_same_v<T, Val::VInt>)  return std::to_string(x.value);
            else if constexpr (std::is_same_v<T, Val::VStr>)  return "\"" + x.value + "\"";
            else if constexpr (std::is_same_v<T, Val::VBool>) return x.value ? "true" : "false";
            else return "null";
        }, v.data);
    }

    static std::string default_for_ty(const Ty& t) {
        return std::visit([](const auto& x) -> std::string {
            using T = std::decay_t<decltype(x)>;
            if constexpr (std::is_same_v<T, Ty::TInt>)  return "0";
            else if constexpr (std::is_same_v<T, Ty::TStr>)  return "\"\"";
            else if constexpr (std::is_same_v<T, Ty::TBool>) return "false";
            else return "null";
        }, t.data);
    }

    // Escape a string for use as JSX text content. Curly braces are the JSX
    // expression delimiters, so they (and the HTML specials) must be escaped.
    static std::string escape_jsx(const std::string& s) {
        std::string out;
        for (char c : s) {
            switch (c) {
                case '&': out += "&amp;"; break;
                case '<': out += "&lt;"; break;
                case '>': out += "&gt;"; break;
                case '{': out += "&#123;"; break;
                case '}': out += "&#125;"; break;
                default: out += c;
            }
        }
        return out;
    }

    // Escape a string for use inside a quoted JSX attribute value.
    static std::string escape_attr(const std::string& s) {
        std::string out;
        for (char c : s) {
            switch (c) {
                case '&': out += "&amp;"; break;
                case '"': out += "&quot;"; break;
                default: out += c;
            }
        }
        return out;
    }
};

} // namespace valoric::targets
