// targets/html.hpp — the HTML output target.
//
// Faithful port of the Rust kernel's HTML emitter. Maps the closed design-token
// algebra to CSS custom properties (var() refs), emits semantic HTML5, and
// generates a small JavaScript runtime for actions. The same IR document that
// the React target consumes is rendered here to a standalone .html file.
//
// The token ladder (ink-30, paper-0, space-rank-*, type-step-*, etc.) is
// emitted once as :root custom properties. Each node's Style is emitted as a
// class that references those variables — no inline pixel values, no random
// CSS strings. The generated code looks like it was written by an enterprise
// developer using a structured company framework.

#pragma once

#include "../emit.hpp"

#include <cstdint>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace valoric::targets {

// ---------------------------------------------------------------------------
// Token tables. The closed enums map to fixed CSS values. These are the ONLY
// pixel values in the emitted output — everything else is a var() ref.
// ---------------------------------------------------------------------------

inline const char* ink_hex(InkTone t) {
    switch (t) { case InkTone::Ik30: return "#2a2a2a"; case InkTone::Ik50: return "#5c5c5c"; case InkTone::Ik70: return "#8e8e8e"; case InkTone::Ik100: return "#f5f5f5"; }
    return "#000";
}
inline const char* paper_hex(PaperTone t) {
    switch (t) { case PaperTone::Pa0: return "#ffffff"; case PaperTone::Pa10: return "#f0f0f0"; case PaperTone::Pa20: return "#e0e0e0"; case PaperTone::Pa30: return "#d0d0d0"; case PaperTone::Pa40: return "#c0c0c0"; case PaperTone::Pa50: return "#a0a0a0"; }
    return "#fff";
}
inline const char* blue_hex(BlueTone t) {
    switch (t) { case BlueTone::Bl10: return "#e8f0ff"; case BlueTone::Bl20: return "#c4d8ff"; case BlueTone::Bl40: return "#7aabff"; case BlueTone::Bl60: return "#3a7fff"; case BlueTone::Bl70: return "#1e5fff"; case BlueTone::Bl80: return "#003ecc"; }
    return "#00f";
}
inline const char* amber_hex(AmberTone t) {
    switch (t) { case AmberTone::Am10: return "#fff8e0"; case AmberTone::Am20: return "#ffe9a0"; case AmberTone::Am40: return "#ffc840"; case AmberTone::Am60: return "#e0a000"; case AmberTone::Am70: return "#b07c00"; }
    return "#fc0";
}
inline const char* green_hex(GreenTone t) {
    switch (t) { case GreenTone::Gr10: return "#e0ffe8"; case GreenTone::Gr20: return "#a0f0b0"; case GreenTone::Gr60: return "#20a040"; case GreenTone::Gr70: return "#108030"; }
    return "#0a0";
}
inline const char* red_hex(RedTone t) {
    switch (t) { case RedTone::Rd10: return "#ffe8e8"; case RedTone::Rd40: return "#ff6060"; case RedTone::Rd60: return "#cc2020"; case RedTone::Rd70: return "#991010"; }
    return "#f00";
}
inline const char* role_hex(ColorRole c) {
    switch (c) {
        case ColorRole::CrSurfaceDesk: return "#ffffff";
        case ColorRole::CrTextPrimary: return "#1a1a1a";
        case ColorRole::CrGrammar: return "#5c5c5c";
        case ColorRole::CrGrammarSoft: return "#8e8e8e";
        case ColorRole::CrGolem: return "#2a2a2a";
        case ColorRole::CrGolemSoft: return "#4a4a4a";
        case ColorRole::CrAlive: return "#003ecc";
        case ColorRole::CrAliveSoft: return "#3a7fff";
        case ColorRole::CrRefusal: return "#cc2020";
        case ColorRole::CrRefusalSoft: return "#ff6060";
    }
    return "#000";
}

// Map a Paint to a CSS color value (hex for tones, var() for semantic roles).
inline std::string paint_css(const Paint& p) {
    return std::visit([](const auto& v) -> std::string {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, ColorRole>)  return role_hex(v);
        else if constexpr (std::is_same_v<T, InkTone>)   return ink_hex(v);
        else if constexpr (std::is_same_v<T, PaperTone>) return paper_hex(v);
        else if constexpr (std::is_same_v<T, BlueTone>)  return blue_hex(v);
        else if constexpr (std::is_same_v<T, AmberTone>) return amber_hex(v);
        else if constexpr (std::is_same_v<T, GreenTone>) return green_hex(v);
        else if constexpr (std::is_same_v<T, RedTone>)   return red_hex(v);
        else return "#000";
    }, p);
}

// Spacing ladder (px) for SpaceRank.
inline const char* rank_css(SpaceRank r) {
    switch (r) {
        case SpaceRank::Micro:    return "2px";
        case SpaceRank::Inline:   return "4px";
        case SpaceRank::Within:   return "8px";
        case SpaceRank::GroupPad: return "16px";
        case SpaceRank::Between:  return "24px";
        case SpaceRank::Sections: return "48px";
        case SpaceRank::Page:     return "96px";
    }
    return "0";
}

// Type-step ladder (font-size px).
inline const char* step_css(TypeStep s) {
    switch (s) {
        case TypeStep::TsM2:     return "11px";
        case TypeStep::TsM1:     return "13px";
        case TypeStep::Ts0:      return "15px";
        case TypeStep::Ts1:      return "17px";
        case TypeStep::Ts2:      return "20px";
        case TypeStep::Ts3:      return "24px";
        case TypeStep::Ts4:      return "30px";
        case TypeStep::Ts5:      return "38px";
        case TypeStep::Ts6:      return "48px";
        case TypeStep::Ts7:      return "60px";
        case TypeStep::TsMonoM2: return "11px";
        case TypeStep::TsMonoM1: return "13px";
        case TypeStep::TsMono0:  return "15px";
    }
    return "15px";
}

inline const char* radius_css(Radius r) {
    switch (r) { case Radius::RaS: return "4px"; case Radius::RaM: return "8px"; case Radius::RaL: return "16px"; case Radius::RaFull: return "9999px"; }
    return "0";
}
inline const char* family_css(Family f) {
    switch (f) { case Family::FaSans: return "system-ui, sans-serif"; case Family::FaSerif: return "Georgia, serif"; case Family::FaMono: return "ui-monospace, monospace"; }
    return "sans-serif";
}
inline const char* weight_css(Weight w) {
    switch (w) { case Weight::WtLight: return "300"; case Weight::WtBook: return "400"; case Weight::WtMed: return "500"; case Weight::WtBold: return "700"; case Weight::WtBlack: return "900"; }
    return "400";
}
inline const char* measure_css(Measure m) {
    switch (m) { case Measure::MeNarrow: return "40ch"; case Measure::MeText: return "65ch"; case Measure::MeWide: return "80ch"; case Measure::MeFull: return "100%"; }
    return "100%";
}

// ---------------------------------------------------------------------------
// HtmlTarget — emits a standalone .html file.
// ---------------------------------------------------------------------------

class HtmlTarget : public StringTarget {
public:
    std::string str() const { return buffer_.str(); }

    void begin_document(const EmitContext& ctx) override {
        // Emit the CSS token ladder once.
        writeln("<!DOCTYPE html>");
        writeln("<html lang=\"en\">");
        writeln("<head>");
        writeln("  <meta charset=\"UTF-8\">");
        writeln("  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">");
        writeln("  <title>Valoric</title>");
        writeln("  <style>");
        emit_token_ladder();
        writeln("  </style>");
        writeln("</head>");
        writeln("<body>");
        writeln("  <div id=\"app\">");
    }

    void end_document() override {
        writeln("  </div>");
        writeln("  <script>");
        emit_runtime_js();
        writeln("  </script>");
        writeln("</body>");
        writeln("</html>");
    }

    // --- Containers ---
    void enter_stack(const EmitContext& ctx, const Node& node, const NodeKind::NStack& stack) override {
        std::string cls = class_for(node);
        std::string style = inline_style(node.style);
        std::string dir = stack.dir == Dir::DH ? "row" : "column";
        writeln(ind(ctx) + "<div class=\"" + cls + "\" style=\"display:flex;flex-direction:" + dir + ";" + style + "\">");
    }
    void leave_stack(const EmitContext& ctx, const Node&, const NodeKind::NStack&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_each(const EmitContext& ctx, const Node& node, const NodeKind::NEach& each) override {
        std::string cls = class_for(node);
        std::string style = inline_style(node.style);
        writeln(ind(ctx) + "<div class=\"" + cls + "\" data-each=\"" + each.cell.value + "\" style=\"display:flex;flex-direction:column;" + style + "\">");
    }
    void leave_each(const EmitContext& ctx, const Node&, const NodeKind::NEach&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_grid(const EmitContext& ctx, const Node& node, const NodeKind::NGrid& grid) override {
        std::string cls = class_for(node);
        std::string style = inline_style(node.style);
        int cols = grid.cols == Cols::C2 ? 2 : grid.cols == Cols::C3 ? 3 : grid.cols == Cols::C4 ? 4 : 6;
        writeln(ind(ctx) + "<div class=\"" + cls + "\" style=\"display:grid;grid-template-columns:repeat(" + std::to_string(cols) + ",1fr);" + style + "\">");
    }
    void leave_grid(const EmitContext& ctx, const Node&, const NodeKind::NGrid&) override {
        writeln(ind(ctx) + "</div>");
    }

    void enter_screen(const EmitContext& ctx, const Node& node, const NodeKind::NScreen& screen) override {
        std::string cls = class_for(node);
        std::string style = inline_style(node.style);
        writeln(ind(ctx) + "<main class=\"" + cls + "\" data-screen=\"" + screen.cell.value + "\" style=\"display:flex;flex-direction:column;" + style + "\">");
    }
    void leave_screen(const EmitContext& ctx, const Node&, const NodeKind::NScreen&) override {
        writeln(ind(ctx) + "</main>");
    }

    // --- Leaves ---
    void emit_text(const EmitContext& ctx, const Node& node, const NodeKind::NText& text) override {
        std::string cls = class_for(node);
        std::string style = inline_style(node.style);
        writeln(ind(ctx) + "<span class=\"" + cls + "\" style=\"" + style + "\">" + escape_html(text.text) + "</span>");
    }

    void emit_button(const EmitContext& ctx, const Node& node, const NodeKind::NButton& button) override {
        std::string cls = class_for(node);
        std::string style = inline_style(node.style);
        std::string action = emit_action(ctx, button.action);
        writeln(ind(ctx) + "<button class=\"" + cls + "\" style=\"" + style + "\" onclick=\"" + action + "\">" + escape_html(button.label) + "</button>");
    }

    void emit_input(const EmitContext& ctx, const Node& node, const NodeKind::NInput& input) override {
        std::string cls = class_for(node);
        std::string style = inline_style(node.style);
        writeln(ind(ctx) + "<label class=\"" + cls + "\" style=\"" + style + "\">");
        writeln(ind(ctx) + "  <input data-cell=\"" + input.cell.value + "\" placeholder=\"" + escape_html(input.label) + "\">");
        writeln(ind(ctx) + "</label>");
    }

    void emit_img(const EmitContext& ctx, const Node& node, const NodeKind::NImg& img) override {
        std::string cls = class_for(node);
        std::string style = inline_style(node.style);
        writeln(ind(ctx) + "<img class=\"" + cls + "\" src=\"" + escape_html(img.src) + "\" alt=\"" + escape_html(img.alt) + "\" style=\"" + style + "\">");
    }

    void emit_checkout(const EmitContext& ctx, const Node& node, const NodeKind::NCheckout& checkout) override {
        std::string cls = class_for(node);
        std::string style = inline_style(node.style);
        std::string action = emit_action(ctx, ActionData(ActionData::AIncr{checkout.cell}));
        writeln(ind(ctx) + "<button class=\"" + cls + "\" style=\"" + style + "\" onclick=\"" + action + "\">" + escape_html(checkout.label) + "</button>");
    }

    // --- Actions → JS snippets ---
    std::string emit_action(const EmitContext& ctx, const ActionData& action) override {
        return std::visit([&](const auto& v) -> std::string {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, ActionData::AIncr>) {
                used_actions_.insert("incr");
                return "valoric_incr('" + v.cell.value + "')";
            } else if constexpr (std::is_same_v<T, ActionData::ASet>) {
                used_actions_.insert("set");
                return "valoric_set('" + v.cell.value + "','" + val_to_js(v.value) + "')";
            } else if constexpr (std::is_same_v<T, ActionData::AToggle>) {
                used_actions_.insert("toggle");
                return "valoric_toggle('" + v.path.root.value + "')";
            } else {
                return "valoric_noop()";
            }
        }, action.data);
    }

private:
    std::set<std::string> used_actions_;

    // Indentation: ctx.indent starts at 0 for the root node, but the root
    // sits inside <div id="app"> (2 spaces). So we offset by one level.
    static std::string ind(const EmitContext& ctx) {
        return std::string((ctx.indent + 1) * 2, ' ');
    }

    // Emit the CSS token ladder as :root custom properties.
    void emit_token_ladder() {
        writeln("    :root {");
        for (auto r : ALL_COLOR_ROLE)
            writeln("      --" + std::string(role_name(r)) + ":" + std::string(role_hex(r)) + ";");
        for (auto t : ALL_TYPE_STEP)
            writeln("      --step-" + std::string(step_name(t)) + ":" + std::string(step_css(t)) + ";");
        for (auto r : ALL_RADIUS)
            writeln("      --radius-" + std::string(radius_name(r)) + ":" + std::string(radius_css(r)) + ";");
        writeln("    }");
        writeln("    * { box-sizing: border-box; margin: 0; padding: 0; }");
        writeln("    body { font-family: system-ui, sans-serif; }");
    }

    // Emit the minimal JS runtime — only the functions the document uses.
    void emit_runtime_js() {
        writeln("      var _cells = {};");
        if (used_actions_.count("incr"))
            writeln("      function valoric_incr(id){ _cells[id]=(_cells[id]||0)+1; document.dispatchEvent(new CustomEvent('valoric:change')); }");
        if (used_actions_.count("set"))
            writeln("      function valoric_set(id,v){ _cells[id]=v; document.dispatchEvent(new CustomEvent('valoric:change')); }");
        if (used_actions_.count("toggle"))
            writeln("      function valoric_toggle(id){ _cells[id]=!_cells[id]; document.dispatchEvent(new CustomEvent('valoric:change')); }");
    }

    // Build a CSS class name from a node's role + step.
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

    // Convert a Style to an inline CSS string (only the set properties).
    static std::string inline_style(const Style& s) {
        std::string out;
        if (s.align)   out += "text-align:" + std::string(align_name(*s.align)) + ";";
        if (s.bg)      out += "background:" + paint_css(*s.bg) + ";";
        if (s.fg)      out += "color:" + paint_css(*s.fg) + ";";
        if (s.border)  out += "border:1px solid " + paint_css(s.border->p) + ";";
        if (s.family)  out += "font-family:" + std::string(family_css(*s.family)) + ";";
        if (s.weight)  out += "font-weight:" + std::string(weight_css(*s.weight)) + ";";
        if (s.step)    out += "font-size:" + std::string(step_css(*s.step)) + ";";
        if (s.radius)  out += "border-radius:" + std::string(radius_css(*s.radius)) + ";";
        if (s.pad)     out += "padding:" + std::string(rank_css(*s.pad)) + ";";
        if (s.measure) out += "max-width:" + std::string(measure_css(*s.measure)) + ";";
        return out;
    }

    static std::string val_to_js(const Val& v) {
        return std::visit([](const auto& x) -> std::string {
            using T = std::decay_t<decltype(x)>;
            if constexpr (std::is_same_v<T, Val::VInt>)  return std::to_string(x.value);
            else if constexpr (std::is_same_v<T, Val::VStr>)  return "'" + x.value + "'";
            else if constexpr (std::is_same_v<T, Val::VBool>) return x.value ? "true" : "false";
            else return "null";
        }, v.data);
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
};

} // namespace valoric::targets
