// scale.hpp — the closed design-token algebra.
//
// Faithful port of valoric-pure-rust/src/scale.rs. A Style is one property of
// the algebra as data: every field is std::optional, all-nullopt is the
// default, and a write returns a new record (never a mutated one). The only
// style derivations in the kernel live here — tighter/looser/smaller/larger/
// soften — each pure, total, saturating at ladder ends.
//
// The closed enums (Dir, Cols, SpaceRank, Ord, Slot, Role) live here as the
// shared primitives both the IR and the token algebra rest on.

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace valoric {

// ---------------------------------------------------------------------------
// Closed enums — shared primitives. No variant is widened without a decision.
// ---------------------------------------------------------------------------

enum class Dir { DH, DV };

// Closed column count — the grid's only integer comes from the enum, never the
// document. (The ir-core spec lists C2 twice by typo; the proven Rust reference
// is C2,C3,C4,C6.)
enum class Cols { C2, C3, C4, C6 };

// Names ARE the ds/tokens.json space ranks.
enum class SpaceRank { Micro, Inline, Within, GroupPad, Between, Sections, Page };

enum class Ord { Up, Down };

enum class Slot { SText, SLabel };

enum class Role { RHead, RSub, RBody, RNote, RNav, RItem, RMedia, RVal, RNone };

// ---------------------------------------------------------------------------
// Tone families. Members are exactly the keys their ramp defines in
// ds/tokens.json — a tone the design system lacks does not compile.
// ---------------------------------------------------------------------------

enum class ColorRole {
    CrSurfaceDesk, CrTextPrimary, CrGrammar, CrGrammarSoft,
    CrGolem, CrGolemSoft, CrAlive, CrAliveSoft, CrRefusal, CrRefusalSoft,
};

enum class InkTone { Ik30, Ik50, Ik70, Ik100 };
enum class PaperTone { Pa0, Pa10, Pa20, Pa30, Pa40, Pa50 };
enum class BlueTone { Bl10, Bl20, Bl40, Bl60, Bl70, Bl80 };
enum class AmberTone { Am10, Am20, Am40, Am60, Am70 };
enum class GreenTone { Gr10, Gr20, Gr60, Gr70 };
enum class RedTone { Rd10, Rd40, Rd60, Rd70 };

// Paint is a closed sum type — the spec's `enum class Paint { PRole(ColorRole),
// ... }` is pseudocode for a sum type; the faithful C++ form is a variant.
using Paint = std::variant<ColorRole, InkTone, PaperTone, BlueTone, AmberTone, GreenTone, RedTone>;

enum class TypeStep {
    TsM2, TsM1, Ts0, Ts1, Ts2, Ts3, Ts4, Ts5, Ts6, Ts7,
    TsMonoM2, TsMonoM1, TsMono0,
};

enum class Radius { RaS, RaM, RaL, RaFull };
enum class Motion { MoFast, MoBase, MoSlow };
enum class Stroke { SkHair, SkThin, SkThick };

struct Border { Stroke w; Paint p; };

inline bool operator==(const Border& a, const Border& b) { return a.w == b.w && a.p == b.p; }

enum class Elev { ElSoft, ElMid, ElDeep, ElHard };
enum class Measure { MeNarrow, MeText, MeWide, MeFull };
enum class Align { AlStart, AlCenter, AlEnd };
enum class Family { FaSans, FaSerif, FaMono };
enum class Weight { WtLight, WtBook, WtMed, WtBold, WtBlack };
enum class Track { TkTight, TkFlat, TkWide };

// ---------------------------------------------------------------------------
// Style — one property of the algebra as data. All-nullopt is the default.
// ---------------------------------------------------------------------------

struct Style {
    std::optional<Align> align;
    std::optional<Paint> bg;
    std::optional<Border> border;
    std::optional<Family> family;
    std::optional<Paint> fg;
    std::optional<Measure> measure;
    std::optional<Motion> motion;
    std::optional<SpaceRank> pad;
    std::optional<Radius> radius;
    std::optional<Elev> shadow;
    std::optional<TypeStep> step;
    std::optional<Track> track;
    std::optional<Weight> weight;
};

inline bool operator==(const Style& a, const Style& b) noexcept {
    return a.align == b.align && a.bg == b.bg && a.border == b.border &&
           a.family == b.family && a.fg == b.fg && a.measure == b.measure &&
           a.motion == b.motion && a.pad == b.pad && a.radius == b.radius &&
           a.shadow == b.shadow && a.step == b.step && a.track == b.track &&
           a.weight == b.weight;
}

// ---------------------------------------------------------------------------
// Ladder membership
// ---------------------------------------------------------------------------

inline constexpr std::array<ColorRole, 10> ALL_COLOR_ROLE = {{
    ColorRole::CrSurfaceDesk, ColorRole::CrTextPrimary, ColorRole::CrGrammar,
    ColorRole::CrGrammarSoft, ColorRole::CrGolem, ColorRole::CrGolemSoft,
    ColorRole::CrAlive, ColorRole::CrAliveSoft, ColorRole::CrRefusal,
    ColorRole::CrRefusalSoft,
}};

inline constexpr std::array<TypeStep, 13> ALL_TYPE_STEP = {{
    TypeStep::TsM2, TypeStep::TsM1, TypeStep::Ts0, TypeStep::Ts1, TypeStep::Ts2,
    TypeStep::Ts3, TypeStep::Ts4, TypeStep::Ts5, TypeStep::Ts6, TypeStep::Ts7,
    TypeStep::TsMonoM2, TypeStep::TsMonoM1, TypeStep::TsMono0,
}};
// The chrome register: what ui/ may set. Ts5..Ts7 are editorial.
inline constexpr std::array<TypeStep, 8> CHROME_TYPE_STEP = {{
    TypeStep::TsM2, TypeStep::TsM1, TypeStep::Ts0, TypeStep::Ts1, TypeStep::Ts2,
    TypeStep::TsMonoM2, TypeStep::TsMonoM1, TypeStep::TsMono0,
}};

inline constexpr std::array<Radius, 4> ALL_RADIUS = {{
    Radius::RaS, Radius::RaM, Radius::RaL, Radius::RaFull,
}};
inline constexpr std::array<Motion, 3> ALL_MOTION = {{
    Motion::MoFast, Motion::MoBase, Motion::MoSlow,
}};
inline constexpr std::array<Stroke, 3> ALL_STROKE = {{
    Stroke::SkHair, Stroke::SkThin, Stroke::SkThick,
}};
inline constexpr std::array<Elev, 4> ALL_ELEV = {{
    Elev::ElSoft, Elev::ElMid, Elev::ElDeep, Elev::ElHard,
}};
inline constexpr std::array<Measure, 4> ALL_MEASURE = {{
    Measure::MeNarrow, Measure::MeText, Measure::MeWide, Measure::MeFull,
}};
inline constexpr std::array<Align, 3> ALL_ALIGN = {{
    Align::AlStart, Align::AlCenter, Align::AlEnd,
}};
inline constexpr std::array<Family, 3> ALL_FAMILY = {{
    Family::FaSans, Family::FaSerif, Family::FaMono,
}};
inline constexpr std::array<Weight, 5> ALL_WEIGHT = {{
    Weight::WtLight, Weight::WtBook, Weight::WtMed, Weight::WtBold, Weight::WtBlack,
}};
inline constexpr std::array<Track, 3> ALL_TRACK = {{
    Track::TkTight, Track::TkFlat, Track::TkWide,
}};

// Every constructible paint, in wire order: roles first, then each ramp
// ascending. One list feeds emission, reading, refusal text and the gates.
inline std::vector<Paint> all_paints() {
    return {
        Paint{ColorRole::CrSurfaceDesk}, Paint{ColorRole::CrTextPrimary},
        Paint{ColorRole::CrGrammar}, Paint{ColorRole::CrGrammarSoft},
        Paint{ColorRole::CrGolem}, Paint{ColorRole::CrGolemSoft},
        Paint{ColorRole::CrAlive}, Paint{ColorRole::CrAliveSoft},
        Paint{ColorRole::CrRefusal}, Paint{ColorRole::CrRefusalSoft},
        Paint{InkTone::Ik30}, Paint{InkTone::Ik50},
        Paint{InkTone::Ik70}, Paint{InkTone::Ik100},
        Paint{PaperTone::Pa0}, Paint{PaperTone::Pa10},
        Paint{PaperTone::Pa20}, Paint{PaperTone::Pa30},
        Paint{PaperTone::Pa40}, Paint{PaperTone::Pa50},
        Paint{BlueTone::Bl10}, Paint{BlueTone::Bl20},
        Paint{BlueTone::Bl40}, Paint{BlueTone::Bl60},
        Paint{BlueTone::Bl70}, Paint{BlueTone::Bl80},
        Paint{AmberTone::Am10}, Paint{AmberTone::Am20},
        Paint{AmberTone::Am40}, Paint{AmberTone::Am60},
        Paint{AmberTone::Am70},
        Paint{GreenTone::Gr10}, Paint{GreenTone::Gr20},
        Paint{GreenTone::Gr60}, Paint{GreenTone::Gr70},
        Paint{RedTone::Rd10}, Paint{RedTone::Rd40},
        Paint{RedTone::Rd60}, Paint{RedTone::Rd70},
    };
}

// ---------------------------------------------------------------------------
// Composition closure — the ONLY style derivations in the kernel. Pure, total,
// saturating at ladder ends.
// ---------------------------------------------------------------------------

inline SpaceRank tighter(SpaceRank r) {
    switch (r) {
        case SpaceRank::Micro:   return SpaceRank::Micro;
        case SpaceRank::Inline:  return SpaceRank::Micro;
        case SpaceRank::Within:  return SpaceRank::Inline;
        case SpaceRank::GroupPad:return SpaceRank::Within;
        case SpaceRank::Between: return SpaceRank::GroupPad;
        case SpaceRank::Sections:return SpaceRank::Between;
        case SpaceRank::Page:    return SpaceRank::Sections;
    }
    return r;
}

inline SpaceRank looser(SpaceRank r) {
    switch (r) {
        case SpaceRank::Micro:   return SpaceRank::Inline;
        case SpaceRank::Inline:  return SpaceRank::Within;
        case SpaceRank::Within:  return SpaceRank::GroupPad;
        case SpaceRank::GroupPad:return SpaceRank::Between;
        case SpaceRank::Between: return SpaceRank::Sections;
        case SpaceRank::Sections:return SpaceRank::Page;
        case SpaceRank::Page:    return SpaceRank::Page;
    }
    return r;
}

inline TypeStep smaller(TypeStep s) {
    switch (s) {
        case TypeStep::TsM2:      return TypeStep::TsM2;
        case TypeStep::TsM1:      return TypeStep::TsM2;
        case TypeStep::Ts0:       return TypeStep::TsM1;
        case TypeStep::Ts1:       return TypeStep::Ts0;
        case TypeStep::Ts2:       return TypeStep::Ts1;
        case TypeStep::Ts3:       return TypeStep::Ts2;
        case TypeStep::Ts4:       return TypeStep::Ts3;
        case TypeStep::Ts5:       return TypeStep::Ts4;
        case TypeStep::Ts6:       return TypeStep::Ts5;
        case TypeStep::Ts7:       return TypeStep::Ts6;
        case TypeStep::TsMonoM2:  return TypeStep::TsMonoM2;
        case TypeStep::TsMonoM1:  return TypeStep::TsMonoM2;
        case TypeStep::TsMono0:   return TypeStep::TsMonoM1;
    }
    return s;
}

inline TypeStep larger(TypeStep s) {
    switch (s) {
        case TypeStep::TsM2:      return TypeStep::TsM1;
        case TypeStep::TsM1:      return TypeStep::Ts0;
        case TypeStep::Ts0:       return TypeStep::Ts1;
        case TypeStep::Ts1:       return TypeStep::Ts2;
        case TypeStep::Ts2:       return TypeStep::Ts3;
        case TypeStep::Ts3:       return TypeStep::Ts4;
        case TypeStep::Ts4:       return TypeStep::Ts5;
        case TypeStep::Ts5:       return TypeStep::Ts6;
        case TypeStep::Ts6:       return TypeStep::Ts7;
        case TypeStep::Ts7:       return TypeStep::Ts7;
        case TypeStep::TsMonoM2:  return TypeStep::TsMonoM1;
        case TypeStep::TsMonoM1:  return TypeStep::TsMono0;
        case TypeStep::TsMono0:   return TypeStep::TsMono0;
    }
    return s;
}

inline ColorRole soften(ColorRole c) {
    switch (c) {
        case ColorRole::CrGrammar:  return ColorRole::CrGrammarSoft;
        case ColorRole::CrGolem:    return ColorRole::CrGolemSoft;
        case ColorRole::CrAlive:    return ColorRole::CrAliveSoft;
        case ColorRole::CrRefusal:  return ColorRole::CrRefusalSoft;
        default:                    return c;
    }
}

// ---------------------------------------------------------------------------
// Names / readers
// ---------------------------------------------------------------------------

inline const char* role_name(ColorRole c) {
    switch (c) {
        case ColorRole::CrSurfaceDesk: return "surface-desk";
        case ColorRole::CrTextPrimary:return "text-primary";
        case ColorRole::CrGrammar:     return "grammar";
        case ColorRole::CrGrammarSoft: return "grammar-soft";
        case ColorRole::CrGolem:       return "golem";
        case ColorRole::CrGolemSoft:   return "golem-soft";
        case ColorRole::CrAlive:       return "alive";
        case ColorRole::CrAliveSoft:   return "alive-soft";
        case ColorRole::CrRefusal:     return "refusal";
        case ColorRole::CrRefusalSoft: return "refusal-soft";
    }
    return "";
}

inline const char* step_name(TypeStep s) {
    switch (s) {
        case TypeStep::TsM2:     return "_2";
        case TypeStep::TsM1:     return "_1";
        case TypeStep::Ts0:      return "0";
        case TypeStep::Ts1:      return "1";
        case TypeStep::Ts2:      return "2";
        case TypeStep::Ts3:      return "3";
        case TypeStep::Ts4:      return "4";
        case TypeStep::Ts5:      return "5";
        case TypeStep::Ts6:      return "6";
        case TypeStep::Ts7:      return "7";
        case TypeStep::TsMonoM2: return "mono_2";
        case TypeStep::TsMonoM1: return "mono_1";
        case TypeStep::TsMono0:  return "mono0";
    }
    return "";
}

inline const char* radius_name(Radius r) {
    switch (r) { case Radius::RaS: return "s"; case Radius::RaM: return "m"; case Radius::RaL: return "l"; case Radius::RaFull: return "full"; }
    return "";
}
inline const char* motion_name(Motion m) {
    switch (m) { case Motion::MoFast: return "fast"; case Motion::MoBase: return "base"; case Motion::MoSlow: return "slow"; }
    return "";
}
inline const char* stroke_name(Stroke s) {
    switch (s) { case Stroke::SkHair: return "hair"; case Stroke::SkThin: return "thin"; case Stroke::SkThick: return "thick"; }
    return "";
}
inline const char* elev_name(Elev e) {
    switch (e) { case Elev::ElSoft: return "1"; case Elev::ElMid: return "2"; case Elev::ElDeep: return "3"; case Elev::ElHard: return "hard"; }
    return "";
}
inline const char* measure_name(Measure m) {
    switch (m) { case Measure::MeNarrow: return "narrow"; case Measure::MeText: return "text"; case Measure::MeWide: return "wide"; case Measure::MeFull: return "full"; }
    return "";
}
inline const char* align_name(Align a) {
    switch (a) { case Align::AlStart: return "start"; case Align::AlCenter: return "center"; case Align::AlEnd: return "end"; }
    return "";
}
inline const char* family_name(Family f) {
    switch (f) { case Family::FaSans: return "sans"; case Family::FaSerif: return "serif"; case Family::FaMono: return "mono"; }
    return "";
}
inline const char* weight_name(Weight w) {
    switch (w) { case Weight::WtLight: return "light"; case Weight::WtBook: return "book"; case Weight::WtMed: return "med"; case Weight::WtBold: return "bold"; case Weight::WtBlack: return "black"; }
    return "";
}
inline const char* track_name(Track t) {
    switch (t) { case Track::TkTight: return "tight"; case Track::TkFlat: return "flat"; case Track::TkWide: return "wide"; }
    return "";
}
inline const char* cols_name(Cols c) {
    switch (c) { case Cols::C2: return "2"; case Cols::C3: return "3"; case Cols::C4: return "4"; case Cols::C6: return "6"; }
    return "";
}
inline const char* dir_name(Dir d) {
    switch (d) { case Dir::DH: return "h"; case Dir::DV: return "v"; }
    return "";
}
inline const char* rank_name(SpaceRank r) {
    switch (r) {
        case SpaceRank::Micro:    return "micro";
        case SpaceRank::Inline:   return "inline";
        case SpaceRank::Within:   return "within-group";
        case SpaceRank::GroupPad: return "group-pad";
        case SpaceRank::Between:  return "between-groups";
        case SpaceRank::Sections: return "between-sections";
        case SpaceRank::Page:     return "page";
    }
    return "";
}

inline std::optional<ColorRole> read_role(std::string_view s) {
    for (auto r : ALL_COLOR_ROLE) if (role_name(r) == s) return r;
    return std::nullopt;
}
inline std::optional<TypeStep> read_step(std::string_view s) {
    for (auto t : ALL_TYPE_STEP) if (step_name(t) == s) return t;
    return std::nullopt;
}
inline std::optional<Radius> read_radius(std::string_view s) {
    for (auto r : ALL_RADIUS) if (radius_name(r) == s) return r;
    return std::nullopt;
}
inline std::optional<Motion> read_motion(std::string_view s) {
    for (auto m : ALL_MOTION) if (motion_name(m) == s) return m;
    return std::nullopt;
}
inline std::optional<Stroke> read_stroke(std::string_view s) {
    for (auto k : ALL_STROKE) if (stroke_name(k) == s) return k;
    return std::nullopt;
}
inline std::optional<Elev> read_elev(std::string_view s) {
    for (auto e : ALL_ELEV) if (elev_name(e) == s) return e;
    return std::nullopt;
}
inline std::optional<Measure> read_measure(std::string_view s) {
    for (auto m : ALL_MEASURE) if (measure_name(m) == s) return m;
    return std::nullopt;
}
inline std::optional<Align> read_align(std::string_view s) {
    for (auto a : ALL_ALIGN) if (align_name(a) == s) return a;
    return std::nullopt;
}
inline std::optional<Family> read_family(std::string_view s) {
    for (auto f : ALL_FAMILY) if (family_name(f) == s) return f;
    return std::nullopt;
}
inline std::optional<Weight> read_weight(std::string_view s) {
    for (auto w : ALL_WEIGHT) if (weight_name(w) == s) return w;
    return std::nullopt;
}
inline std::optional<Track> read_track(std::string_view s) {
    for (auto t : ALL_TRACK) if (track_name(t) == s) return t;
    return std::nullopt;
}
inline std::optional<Cols> read_cols(std::string_view s) {
    if (s == "2") return Cols::C2; if (s == "3") return Cols::C3;
    if (s == "4") return Cols::C4; if (s == "6") return Cols::C6;
    return std::nullopt;
}
inline std::optional<SpaceRank> read_rank(std::string_view s) {
    // Order matches SpaceRank::RANKS in the Rust reference.
    if (s == "micro")    return SpaceRank::Micro;
    if (s == "inline")   return SpaceRank::Inline;
    if (s == "within-group")  return SpaceRank::Within;
    if (s == "group-pad")     return SpaceRank::GroupPad;
    if (s == "between-groups")return SpaceRank::Between;
    if (s == "between-sections") return SpaceRank::Sections;
    if (s == "page")     return SpaceRank::Page;
    return std::nullopt;
}

// A tone's key is the digits in its constructor — one spelling, no table.
inline std::string tone_key(InkTone t) {
    switch (t) { case InkTone::Ik30: return "30"; case InkTone::Ik50: return "50"; case InkTone::Ik70: return "70"; case InkTone::Ik100: return "100"; }
    return "";
}
inline std::string tone_key(PaperTone t) {
    switch (t) { case PaperTone::Pa0: return "0"; case PaperTone::Pa10: return "10"; case PaperTone::Pa20: return "20"; case PaperTone::Pa30: return "30"; case PaperTone::Pa40: return "40"; case PaperTone::Pa50: return "50"; }
    return "";
}
inline std::string tone_key(BlueTone t) {
    switch (t) { case BlueTone::Bl10: return "10"; case BlueTone::Bl20: return "20"; case BlueTone::Bl40: return "40"; case BlueTone::Bl60: return "60"; case BlueTone::Bl70: return "70"; case BlueTone::Bl80: return "80"; }
    return "";
}
inline std::string tone_key(AmberTone t) {
    switch (t) { case AmberTone::Am10: return "10"; case AmberTone::Am20: return "20"; case AmberTone::Am40: return "40"; case AmberTone::Am60: return "60"; case AmberTone::Am70: return "70"; }
    return "";
}
inline std::string tone_key(GreenTone t) {
    switch (t) { case GreenTone::Gr10: return "10"; case GreenTone::Gr20: return "20"; case GreenTone::Gr60: return "60"; case GreenTone::Gr70: return "70"; }
    return "";
}
inline std::string tone_key(RedTone t) {
    switch (t) { case RedTone::Rd10: return "10"; case RedTone::Rd40: return "40"; case RedTone::Rd60: return "60"; case RedTone::Rd70: return "70"; }
    return "";
}

inline std::string paint_var(const Paint& p) {
    return std::visit([](const auto& v) -> std::string {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, ColorRole>)  return std::string("semantic-") + role_name(v);
        else if constexpr (std::is_same_v<T, InkTone>)   return std::string("ink-")   + tone_key(v);
        else if constexpr (std::is_same_v<T, PaperTone>) return std::string("paper-") + tone_key(v);
        else if constexpr (std::is_same_v<T, BlueTone>)  return std::string("blue-")  + tone_key(v);
        else if constexpr (std::is_same_v<T, AmberTone>) return std::string("amber-") + tone_key(v);
        else if constexpr (std::is_same_v<T, GreenTone>) return std::string("green-") + tone_key(v);
        else if constexpr (std::is_same_v<T, RedTone>)   return std::string("red-")   + tone_key(v);
        else return std::string{};
    }, p);
}

inline std::string paint_name(const Paint& p) {
    return std::visit([](const auto& v) -> std::string {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, ColorRole>)  return role_name(v);
        else if constexpr (std::is_same_v<T, InkTone>)   return std::string("ink-")   + tone_key(v);
        else if constexpr (std::is_same_v<T, PaperTone>) return std::string("paper-") + tone_key(v);
        else if constexpr (std::is_same_v<T, BlueTone>)  return std::string("blue-")  + tone_key(v);
        else if constexpr (std::is_same_v<T, AmberTone>) return std::string("amber-") + tone_key(v);
        else if constexpr (std::is_same_v<T, GreenTone>) return std::string("green-") + tone_key(v);
        else if constexpr (std::is_same_v<T, RedTone>)   return std::string("red-")   + tone_key(v);
        else return std::string{};
    }, p);
}

inline std::optional<Paint> read_paint(std::string_view s) {
    for (const auto& p : all_paints()) if (paint_name(p) == s) return p;
    return std::nullopt;
}

// ---------------------------------------------------------------------------
// Style value semantics — writes return new records, never a mutated one.
// ---------------------------------------------------------------------------

inline const char* NONE = "—";

inline Paint rule_ink(const Style& s) {
    return s.border ? s.border->p : Paint{InkTone::Ik30};
}
inline Stroke rule_width(const Style& s) {
    return s.border ? s.border->w : Stroke::SkHair;
}

inline std::optional<Style> set_style(const Style& s, std::string_view prop, std::string_view value) {
    Style n = s;
    if (prop == "Fill") {
        if (value == NONE) { n.bg = std::nullopt; return n; }
        auto bg = read_paint(value);
        if (!bg) return std::nullopt;
        n.bg = bg; return n;
    }
    if (prop == "Ink") {
        if (value == NONE) { n.fg = std::nullopt; return n; }
        auto fg = read_paint(value);
        if (!fg) return std::nullopt;
        n.fg = fg; return n;
    }
    if (prop == "Rule") {
        if (value == NONE) { n.border = std::nullopt; return n; }
        auto k = read_stroke(value);
        if (k) n.border = Border{*k, rule_ink(s)};
        return n;
    }
    if (prop == "Tint") {
        if (value == NONE) { n.border = std::nullopt; return n; }
        auto p = read_paint(value);
        if (p) n.border = Border{rule_width(s), *p};
        return n;
    }
    if (prop == "Shadow")  { n.shadow  = (value == NONE) ? std::nullopt : std::optional(read_elev(value));  return n; }
    if (prop == "Measure") { n.measure = (value == NONE) ? std::nullopt : std::optional(read_measure(value));return n; }
    if (prop == "Align")   { n.align   = (value == NONE) ? std::nullopt : std::optional(read_align(value));  return n; }
    if (prop == "Size")    { n.step    = (value == NONE) ? std::nullopt : std::optional(read_step(value));   return n; }
    if (prop == "Family")  { n.family  = (value == NONE) ? std::nullopt : std::optional(read_family(value)); return n; }
    if (prop == "Weight")  { n.weight  = (value == NONE) ? std::nullopt : std::optional(read_weight(value)); return n; }
    if (prop == "Track")   { n.track   = (value == NONE) ? std::nullopt : std::optional(read_track(value));  return n; }
    if (prop == "Pad")     { n.pad     = (value == NONE) ? std::nullopt : std::optional(read_rank(value));   return n; }
    if (prop == "Radius")  { n.radius  = (value == NONE) ? std::nullopt : std::optional(read_radius(value)); return n; }
    if (prop == "Motion")  { n.motion  = (value == NONE) ? std::nullopt : std::optional(read_motion(value)); return n; }
    return std::nullopt;
}

inline std::string get_style(const Style& s, std::string_view prop) {
    if (prop == "Fill")    return s.bg     ? paint_name(*s.bg)                    : NONE;
    if (prop == "Ink")     return s.fg     ? paint_name(*s.fg)                    : NONE;
    if (prop == "Rule")    return s.border ? std::string(stroke_name(s.border->w)) : NONE;
    if (prop == "Tint")    return s.border ? paint_name(s.border->p)               : NONE;
    if (prop == "Shadow")  return s.shadow ? std::string(elev_name(*s.shadow))    : NONE;
    if (prop == "Measure") return s.measure? std::string(measure_name(*s.measure)): NONE;
    if (prop == "Align")   return s.align  ? std::string(align_name(*s.align))    : NONE;
    if (prop == "Size")    return s.step   ? std::string(step_name(*s.step))      : NONE;
    if (prop == "Family")  return s.family ? std::string(family_name(*s.family))  : NONE;
    if (prop == "Weight")  return s.weight ? std::string(weight_name(*s.weight))  : NONE;
    if (prop == "Track")   return s.track  ? std::string(track_name(*s.track))    : NONE;
    if (prop == "Pad")     return s.pad    ? std::string(rank_name(*s.pad))       : NONE;
    if (prop == "Radius")  return s.radius ? std::string(radius_name(*s.radius))  : NONE;
    if (prop == "Motion")  return s.motion ? std::string(motion_name(*s.motion))  : NONE;
    return NONE;
}

inline constexpr std::array<const char*, 13> PROP_NAMES = {{
    "Fill", "Ink", "Rule", "Tint", "Shadow", "Measure", "Align",
    "Size", "Family", "Weight", "Track", "Pad", "Radius",
}};

} // namespace valoric
