// targets/vue.hpp — the Vue 3 SFC output target.
//
// Emits a single-file Vue 3 component (<script setup> + <template>). Each Cell
// becomes a ref(); each Action becomes an inline JS expression. The closed
// design-token algebra the HTML target uses is rendered here as inline style
// objects resolved from the token ladder — no inline pixel literals.
//
// Mirrors the structure of react.hpp: the Target base class owns nothing about
// Vue syntax; this class answers "given this node, emit this Vue fragment."

#pragma once

#include "../emit.hpp"
#include "../targets/html.hpp"

#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace valoric::targets {

class VueTarget : public StringTarget {
private:
    static std::string ind(const EmitContext& ctx) {
        return std::string((ctx.indent + 2) * 2, ' ');
    }

    // closed token algebra -> Vue inline-style map entries
    static std::vector<std::string> style_map(const Style& s) {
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

    static std::string style_obj(const std::vector<std::string>& props) {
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
            else if constexpr (std::is_same_v<U, Val::VStr>)  return "'" + x.value + "'";
            else if constexpr (std::is_same_v<U, Val::VBool>) return x.value ? "true" : "false";
            else return "null";
        }, v.data);
    }

    static std::string default_for_ty(const Ty& t) {
        return std::visit([](const auto& x) -> std::string {
            using T = std::decay_t<decltype(x)>;
            if constexpr (std::is_same_v<T, Ty::TInt>)  return "0";
            else if constexpr (std::is_same_v<T, Ty::TStr>)  return "''";
            else if constexpr (std::is_same_v<T, Ty::TBool>) return "false";
            else return "null";
        }, t.data);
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
        writeln("<script setup>");
        if (!ctx.app.cells.empty())
            writeln("import { ref } from 'vue';");
        writeln("");
        for (const auto& cell : ctx.app.cells) {
            std::string name = cell.id.value;
            std::string init = cell.init ? val_to_js(*cell.init) : default_for_ty(cell.type);
            writeln("const " + name + " = ref(" + init + ");");
        }
        if (!ctx.app.cells.empty()) writeln("");
        writeln("function valoric_incr(id, cells){ cells[id] = (cells[id]||0) + 1; }");
        writeln("</script>");
        writeln("");
        writeln("<template>");
        writeln("  <div id=\"app\">");
    }

    void end_document() override {
        writeln("  </div>");
        writeln("</template>");
    }

    // --- Containers ---
    void enter_stack(const EmitContext& ctx, const Node& node, const NodeKind::NStack& stack) override {
        std::string dir = stack.dir == Dir::DH ? "row" : "column";
        std::vector<std::string> style;
        style.push_back("display:'flex'");
        style.push_back("flexDirection:'" + dir + "'");
        style.push_back("gap:'" + std::string(rank_css(stack.rank)) + "'");
        auto sp = style_map(node.style);
        style.insert(style.end(), sp.begin(), sp.end());
        writeln(ind(ctx) + "<div" + style_obj(style) + ">");
    }
    void leave_stack(const EmitContext& ctx, const Node&, const NodeKind::NStack&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_each(const EmitContext& ctx, const Node& node, const NodeKind::NEach& each) override {
        std::vector<std::string> style;
        style.push_back("display:'flex'");
        style.push_back("flexDirection:'column'");
        auto sp = style_map(node.style);
        style.insert(style.end(), sp.begin(), sp.end());
        writeln(ind(ctx) + "<div v-for=\"item in " + each.cell.value + "\"" + style_obj(style) + ">");
    }
    void leave_each(const EmitContext& ctx, const Node&, const NodeKind::NEach&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_grid(const EmitContext& ctx, const Node& node, const NodeKind::NGrid& grid) override {
        int cols = grid.cols == Cols::C2 ? 2 : grid.cols == Cols::C3 ? 3 : grid.cols == Cols::C4 ? 4 : 6;
        std::vector<std::string> style;
        style.push_back("display:'grid'");
        style.push_back("gridTemplateColumns:'repeat(" + std::to_string(cols) + ",1fr)'");
        auto sp = style_map(node.style);
        style.insert(style.end(), sp.begin(), sp.end());
        writeln(ind(ctx) + "<div" + style_obj(style) + ">");
    }
    void leave_grid(const EmitContext& ctx, const Node&, const NodeKind::NGrid&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_screen(const EmitContext& ctx, const Node& node, const NodeKind::NScreen& screen) override {
        std::vector<std::string> style;
        style.push_back("display:'flex'");
        style.push_back("flexDirection:'column'");
        auto sp = style_map(node.style);
        style.insert(style.end(), sp.begin(), sp.end());
        writeln(ind(ctx) + "<main v-for=\"item in " + screen.cell.value + "\"" + style_obj(style) + ">");
    }
    void leave_screen(const EmitContext& ctx, const Node&, const NodeKind::NScreen&) override {
        writeln(ind(ctx) + "</main>");
    }

    // --- Leaves ---
    void emit_text(const EmitContext& ctx, const Node& node, const NodeKind::NText& text) override {
        auto sp = style_map(node.style);
        writeln(ind(ctx) + "<span" + style_obj(sp) + ">" + escape_html(text.text) + "</span>");
    }

    void emit_button(const EmitContext& ctx, const Node& node, const NodeKind::NButton& button) override {
        auto sp = style_map(node.style);
        std::string action = emit_action(ctx, button.action);
        std::string handler = action.empty() ? "" : " @click=\"" + action + "\"";
        writeln(ind(ctx) + "<button" + style_obj(sp) + handler + ">" + escape_html(button.label) + "</button>");
    }

    void emit_input(const EmitContext& ctx, const Node& node, const NodeKind::NInput& input) override {
        auto sp = style_map(node.style);
        writeln(ind(ctx) + "<label" + style_obj(sp) + ">");
        writeln(ind(ctx) + "  <input v-model=\"" + input.cell.value + "\" placeholder=\"" + escape_attr(input.label) + "\">");
        writeln(ind(ctx) + "</label>");
    }

    void emit_img(const EmitContext& ctx, const Node& node, const NodeKind::NImg& img) override {
        auto sp = style_map(node.style);
        writeln(ind(ctx) + "<img src=\"" + escape_attr(img.src) + "\" alt=\"" + escape_attr(img.alt) + "\"" + style_obj(sp) + ">");
    }

    void emit_checkout(const EmitContext& ctx, const Node& node, const NodeKind::NCheckout& checkout) override {
        auto sp = style_map(node.style);
        std::string action = emit_action(ctx, ActionData(ActionData::AIncr{checkout.cell}));
        std::string handler = action.empty() ? "" : " @click=\"" + action + "\"";
        writeln(ind(ctx) + "<button" + style_obj(sp) + handler + ">" + escape_html(checkout.label) + "</button>");
    }

    std::string emit_action(const EmitContext& /*ctx*/, const ActionData& action) override {
        return std::visit([&](const auto& v) -> std::string {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, ActionData::AIncr>) {
                return v.cell.value + "++";
            } else if constexpr (std::is_same_v<T, ActionData::ASet>) {
                return v.cell.value + "=" + val_to_js(v.value);
            } else if constexpr (std::is_same_v<T, ActionData::AToggle>) {
                return v.path.root.value + "=!" + v.path.root.value;
            } else {
                return "";
            }
        }, action.data);
    }
};

} // namespace valoric::targets
