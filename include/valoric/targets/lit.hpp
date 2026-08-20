// targets/lit.hpp — the Lit (Web Components) output target.
//
// Emits a single LitElement class. Each Cell becomes a @property(); each
// Action becomes an inline arrow function. The closed design-token algebra is
// rendered as inline style attributes.

#pragma once

#include "../emit.hpp"
#include "../targets/html.hpp"

#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace valoric::targets {

class LitTarget : public StringTarget {
private:
    std::set<std::string> cell_ids_;
    std::set<std::string> handlers_;

    static std::string ind(const EmitContext& ctx) {
        return std::string((ctx.indent + 3) * 2, ' ');
    }

    static std::vector<std::string> style_inline(const Style& s) {
        std::vector<std::string> p;
        if (s.align)   p.push_back("text-align:" + std::string(align_name(*s.align)));
        if (s.bg)      p.push_back("background:" + paint_css(*s.bg));
        if (s.fg)      p.push_back("color:" + paint_css(*s.fg));
        if (s.border)  p.push_back("border:1px solid " + paint_css(s.border->p));
        if (s.family)  p.push_back("font-family:" + std::string(family_css(*s.family)));
        if (s.weight)  p.push_back("font-weight:" + std::string(weight_css(*s.weight)));
        if (s.step)    p.push_back("font-size:" + std::string(step_css(*s.step)));
        if (s.radius)  p.push_back("border-radius:" + std::string(radius_css(*s.radius)));
        if (s.pad)     p.push_back("padding:" + std::string(rank_css(*s.pad)));
        if (s.measure) p.push_back("max-width:" + std::string(measure_css(*s.measure)));
        return p;
    }

    static std::string style_attr(const std::vector<std::string>& props) {
        if (props.empty()) return "";
        std::string s = " style=\"";
        for (size_t i = 0; i < props.size(); ++i) {
            if (i) s += ";";
            s += props[i];
        }
        s += "\"";
        return s;
    }

    static std::string val_to_js(const Val& v) {
        return std::visit([](const auto& x) -> std::string {
            using U = std::decay_t<decltype(x)>;
            if constexpr (std::is_same_v<U, Val::VInt>)  return std::to_string(x.value);
            else if constexpr (std::is_same_v<U, Val::VStr>)  return "\"" + x.value + "\"";
            else if constexpr (std::is_same_v<U, Val::VBool>) return x.value ? "true" : "false";
            else return "null";
        }, v.data);
    }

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

    static std::string escape_html(const std::string& s) {
        std::string out;
        for (char c : s) {
            switch (c) {
                case '&': out += "&amp;"; break;
                case '<': out += "&lt;"; break;
                case '>': out += "&gt;"; break;
                case '"': out += "&quot;"; break;
                default: out += c;
            }
        }
        return out;
    }

public:
    std::string str() const { return buffer_.str(); }

    void begin_document(const EmitContext& ctx) override {
        // Collect cell ids for property declarations.
        for (const auto& c : ctx.app.cells) cell_ids_.insert(c.id.value);

        writeln("import { LitElement, html, css } from 'lit';");
        writeln("import { customElement } from 'lit/decorators.js';");
        writeln("");
        writeln("@customElement('app-root')");
        writeln("export class AppRoot extends LitElement {");
        writeln("  static styles = css`:host { display: block; }`;");
        writeln("");
        for (const auto& c : ctx.app.cells) {
            std::string init = c.init ? val_to_js(*c.init) : "0";
            writeln("  @property() " + c.id.value + " = " + init + ";");
        }
        if (!ctx.app.cells.empty()) writeln("");
        writeln("  render() {");
        writeln("    return html`");
    }

    void end_document() override {
        writeln("    `;");
        writeln("  }");
        // Emit handler methods for used actions.
        for (const auto& h : handlers_) {
            writeln("");
            writeln("  " + h + "() {");
            writeln("    // action handler");
            writeln("  }");
        }
        writeln("}");
    }

    // --- Containers ---
    void enter_stack(const EmitContext& ctx, const Node& node, const NodeKind::NStack& stack) override {
        std::string dir = stack.dir == Dir::DH ? "row;flex-wrap:wrap" : "column";
        std::string lead = "display:flex;flex-direction:" + dir + ";gap:" + rank_css(stack.rank);
        auto sp = style_inline(node.style);
        sp.push_back(lead);
        writeln(ind(ctx) + "<div" + style_attr(sp) + ">");
    }
    void leave_stack(const EmitContext& ctx, const Node&, const NodeKind::NStack&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_each(const EmitContext& ctx, const Node& node, const NodeKind::NEach& each) override {
        auto sp = style_inline(node.style);
        writeln(ind(ctx) + "<div" + style_attr(sp) + ">");
        writeln(ind(ctx) + "  " + each.cell.value + ".map((item) => html`");
        writeln(ind(ctx) + "    <div>");
    }
    void leave_each(const EmitContext& ctx, const Node&, const NodeKind::NEach&) override {
        writeln(ind(ctx) + "    </div>");
        writeln(ind(ctx) + "  `)");
        writeln(ind(ctx) + "</div>");
    }

    void enter_grid(const EmitContext& ctx, const Node& node, const NodeKind::NGrid& grid) override {
        int cols = grid.cols == Cols::C2 ? 2 : grid.cols == Cols::C3 ? 3 : grid.cols == Cols::C4 ? 4 : 6;
        std::string lead = "display:grid;grid-template-columns:repeat(" + std::to_string(cols) + ",minmax(0,1fr));gap:" + rank_css(grid.rank);
        auto sp = style_inline(node.style);
        sp.push_back(lead);
        writeln(ind(ctx) + "<div" + style_attr(sp) + ">");
    }
    void leave_grid(const EmitContext& ctx, const Node&, const NodeKind::NGrid&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_screen(const EmitContext& ctx, const Node& node, const NodeKind::NScreen& screen) override {
        auto sp = style_inline(node.style);
        writeln(ind(ctx) + "<div" + style_attr(sp) + ">");
    }
    void leave_screen(const EmitContext& ctx, const Node&, const NodeKind::NScreen&) override {
        writeln(ind(ctx) + "</div>");
    }

    // --- Leaves ---
    void emit_text(const EmitContext& ctx, const Node& node, const NodeKind::NText& text) override {
        auto sp = style_inline(node.style);
        writeln(ind(ctx) + "<span" + style_attr(sp) + ">" + escape_html(text.text) + "</span>");
    }

    void emit_button(const EmitContext& ctx, const Node& node, const NodeKind::NButton& button) override {
        auto sp = style_inline(node.style);
        std::string action = emit_action(ctx, button.action);
        std::string handler = action.empty() ? "" : " @click=\"" + action + "\"";
        handlers_.insert(action);
        writeln(ind(ctx) + "<button type=\"button\"" + style_attr(sp) + handler + ">" + escape_html(button.label) + "</button>");
    }

    void emit_input(const EmitContext& ctx, const Node& node, const NodeKind::NInput& input) override {
        auto sp = style_inline(node.style);
        writeln(ind(ctx) + "<label" + style_attr(sp) + ">");
        writeln(ind(ctx) + "  <input .value=\"${" + input.cell.value + "}\" placeholder=\"" + escape_attr(input.label) + "\" @input=\"${(e) => this." + input.cell.value + " = e.target.value}\">");
        writeln(ind(ctx) + "</label>");
    }

    void emit_img(const EmitContext& ctx, const Node& node, const NodeKind::NImg& img) override {
        auto sp = style_inline(node.style);
        writeln(ind(ctx) + "<img src=\"" + escape_attr(img.src) + "\" alt=\"" + escape_attr(img.alt) + "\"" + style_attr(sp) + ">");
    }

    void emit_checkout(const EmitContext& ctx, const Node& node, const NodeKind::NCheckout& checkout) override {
        auto sp = style_inline(node.style);
        std::string action = "checkout";
        std::string handler = " @click=\"" + action + "\"";
        handlers_.insert(action);
        writeln(ind(ctx) + "<button type=\"button\"" + style_attr(sp) + handler + ">" + escape_html(checkout.label) + "</button>");
    }

    std::string emit_action(const EmitContext& /*ctx*/, const ActionData& action) override {
        return std::visit([&](const auto& v) -> std::string {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, ActionData::AIncr>) {
                return "() => this." + v.cell.value + "++";
            } else if constexpr (std::is_same_v<T, ActionData::ASet>) {
                return "() => this." + v.cell.value + " = " + val_to_js(v.value);
            } else if constexpr (std::is_same_v<T, ActionData::AToggle>) {
                return "() => this." + v.path.root.value + " = !this." + v.path.root.value;
            } else {
                return "";
            }
        }, action.data);
    }
};

} // namespace valoric::targets
