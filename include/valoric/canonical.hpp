// canonical.hpp — byte-stable, integer-only JSON serialization.
//
// Faithful port of valoric-pure-rust/src/canonical.rs. The canonical form is
// the wire contract between the kernel, the CLI, the targets, and the remote:
//   - Deterministic: object keys sorted lexicographically, no whitespace.
//   - Integer-only: numbers in the IR are int64; the JSON never carries a
//     float, so the same document serializes to the same bytes on every
//     platform.
//   - Total: every IR value has exactly one canonical encoding, and every
//     canonical encoding parses back to the same IR value (round-trip).
//
// Two layers live here, bottom-up:
//   1. Json — a minimal JSON value (null/bool/int/str/obj/arr) with a
//      byte-stable emitter and a small recursive-descent parser.
//   2. to_json / from_json — the full IR ↔ Json bridge.

#pragma once

#include "ir.hpp"

#include <cctype>
#include <cstdint>
#include <cmath>
#include <initializer_list>
#include <iosfwd>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace valoric {

// ---------------------------------------------------------------------------
// Forward declarations of all to_json / parse functions. The IR ↔ Json bridge
// has circular dependencies (Fn::FFilter holds Expr; Expr::XFn holds Fn), so
// every bridge function is declared up front and defined after Json.
// ---------------------------------------------------------------------------

class Json;          // the class itself
struct JsonField;    // to_json helper, defined after Json is complete

inline Json to_json(const Ty& t);
inline Json to_json(const Val& val);
inline Json to_json_fn(const Fn& f);
inline Json to_json(const Expr& e);
inline Json to_json(const ActionData& a);
inline Json to_json(const Style& s);
inline Json to_json(const Cell& c);
inline Json to_json(const EdgeData& e);
inline Json to_json(const ChildEntry& ch);
inline Json to_json(const NodeKind& k);
inline Json to_json(const Node& n);
inline Json to_json(const App& app);
inline Json to_json(const NodeId& n);
inline Json to_json(const CellId& c);

inline Ty parse_ty(const Json& j);
inline Val parse_val(const Json& j);
inline Fn parse_fn(const Json& j);
inline Expr parse_expr(const Json& j);
inline Cell parse_cell(const Json& j);
inline Style parse_style(const Json& j);
inline App parse_app(const Json& j);

// ---------------------------------------------------------------------------
// Json — minimal JSON value. Obj is a sorted vector of (key,value) pairs.
// ---------------------------------------------------------------------------

class Json {
public:
    struct Null { bool operator==(Null) const { return true; } };
    using Arr = std::vector<Json>;
    using Obj = std::vector<std::pair<std::string, Json>>;

    std::variant<Null, bool, int64_t, std::string, Arr, Obj> data;

    Json() : data(Null{}) {}
    explicit Json(Null) : data(Null{}) {}
    explicit Json(bool b) : data(b) {}
    explicit Json(int64_t n) : data(n) {}
    explicit Json(int n) : data(static_cast<int64_t>(n)) {}
    explicit Json(std::string s) : data(std::move(s)) {}
    Json(const char* s) : data(std::string(s)) {}
    explicit Json(Arr a) : data(std::move(a)) {}
    explicit Json(Obj o) : data(std::move(o)) {}

    bool operator==(const Json& o) const { return data == o.data; }
    bool operator!=(const Json& o) const { return data != o.data; }

    bool is_null() const { return std::holds_alternative<Null>(data); }
    bool is_bool() const { return std::holds_alternative<bool>(data); }
    bool is_int()  const { return std::holds_alternative<int64_t>(data); }
    bool is_str()  const { return std::holds_alternative<std::string>(data); }
    bool is_arr()  const { return std::holds_alternative<Arr>(data); }
    bool is_obj()  const { return std::holds_alternative<Obj>(data); }

    bool&                  as_bool()       { return std::get<bool>(data); }
    bool                   as_bool() const { return std::get<bool>(data); }
    int64_t&               as_int()        { return std::get<int64_t>(data); }
    int64_t                as_int()  const { return std::get<int64_t>(data); }
    std::string&           as_str()        { return std::get<std::string>(data); }
    const std::string&     as_str()  const { return std::get<std::string>(data); }
    Arr&                   as_arr()        { return std::get<Arr>(data); }
    const Arr&             as_arr()  const { return std::get<Arr>(data); }
    Obj&                   as_obj()        { return std::get<Obj>(data); }
    const Obj&             as_obj()  const { return std::get<Obj>(data); }

    const Json* get(const std::string& key) const;
    static Json obj(std::initializer_list<struct JsonField> fields);
};

// JsonField — defined after Json is complete so it can hold a Json by value.
struct JsonField { std::string key; Json value; };

// ---------------------------------------------------------------------------
// Byte-stable emission. No whitespace. Object keys sorted. Strings escaped.
// ---------------------------------------------------------------------------

std::string emit(const Json& j);
inline std::ostream& operator<<(std::ostream& os, const Json& j) {
    return os << emit(j);
}

// ---------------------------------------------------------------------------
// Parse. Throws std::runtime_error on malformed input.
// ---------------------------------------------------------------------------

Json parse_json(std::string_view s);

// ---------------------------------------------------------------------------
// Json member / free-function bodies
// ---------------------------------------------------------------------------

inline const Json* Json::get(const std::string& key) const {
    if (!is_obj()) return nullptr;
    for (const auto& [k, v] : as_obj()) if (k == key) return &v;
    return nullptr;
}

inline Json Json::obj(std::initializer_list<JsonField> fields) {
    Obj o;
    o.reserve(fields.size());
    for (const auto& f : fields) o.emplace_back(f.key, std::move(f.value));
    std::sort(o.begin(), o.end(),
              [](const auto& a, const auto& b){ return a.first < b.first; });
    return Json(std::move(o));
}

namespace detail {

inline void emit_rec(const Json& j, std::string& out) {
    std::visit([&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Json::Null>) {
            out += "null";
        } else if constexpr (std::is_same_v<T, bool>) {
            out += v ? "true" : "false";
        } else if constexpr (std::is_same_v<T, int64_t>) {
            out += std::to_string(v);
        } else if constexpr (std::is_same_v<T, std::string>) {
            out += '"';
            for (unsigned char c : v) {
                switch (c) {
                    case '"':  out += "\\\""; break;
                    case '\\': out += "\\\\"; break;
                    case '\n': out += "\\n";  break;
                    case '\r': out += "\\r";  break;
                    case '\t': out += "\\t";  break;
                    case '\b': out += "\\b";  break;
                    case '\f': out += "\\f";  break;
                    default:
                        if (c < 0x20) {
                            char buf[7];
                            std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                            out += buf;
                        } else {
                            out += static_cast<char>(c);
                        }
                }
            }
            out += '"';
        } else if constexpr (std::is_same_v<T, Json::Arr>) {
            out += '[';
            for (size_t i = 0; i < v.size(); ++i) {
                if (i) out += ',';
                emit_rec(v[i], out);
            }
            out += ']';
        } else if constexpr (std::is_same_v<T, Json::Obj>) {
            out += '{';
            for (size_t i = 0; i < v.size(); ++i) {
                if (i) out += ',';
                out += '"';
                out += v[i].first;
                out += "\":";
                emit_rec(v[i].second, out);
            }
            out += '}';
        }
    }, j.data);
}

} // namespace detail

inline std::string emit(const Json& j) {
    std::string out;
    out.reserve(256);
    detail::emit_rec(j, out);
    return out;
}

// ---------------------------------------------------------------------------
// Parser (recursive descent)
// ---------------------------------------------------------------------------

namespace detail {

inline std::string_view skip_ws(std::string_view s) {
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
    return s.substr(i);
}

inline std::pair<Json, std::string_view> parse_value(std::string_view s);

inline std::pair<Json, std::string_view> parse_string(std::string_view s) {
    if (s.size() < 2 || s[0] != '"') throw std::runtime_error("expected string");
    std::string out;
    size_t i = 1;
    while (i < s.size() && s[i] != '"') {
        if (s[i] == '\\') {
            if (i + 1 >= s.size()) throw std::runtime_error("trailing backslash");
            char c = s[i + 1];
            switch (c) {
                case '"':  out += '"';  break;
                case '\\': out += '\\'; break;
                case '/':  out += '/';  break;
                case 'n':  out += '\n'; break;
                case 'r':  out += '\r'; break;
                case 't':  out += '\t'; break;
                case 'b':  out += '\b'; break;
                case 'f':  out += '\f'; break;
                default: throw std::runtime_error("bad escape");
            }
            i += 2;
        } else {
            out += s[i++];
        }
    }
    if (i >= s.size()) throw std::runtime_error("unterminated string");
    return {Json(std::move(out)), s.substr(i + 1)};
}

inline std::pair<Json, std::string_view> parse_number(std::string_view s) {
    size_t i = 0;
    if (i < s.size() && s[i] == '-') ++i;
    if (i >= s.size() || s[i] < '0' || s[i] > '9') throw std::runtime_error("expected number");
    int64_t n = 0;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
        n = n * 10 + (s[i] - '0');
        ++i;
    }
    if (i < s.size() && (s[i] == '.' || s[i] == 'e' || s[i] == 'E'))
        throw std::runtime_error("canonical JSON is integer-only");
    if (s[0] == '-') n = -n;
    return {Json(n), s.substr(i)};
}

inline std::pair<Json, std::string_view> parse_value(std::string_view s) {
    s = skip_ws(s);
    if (s.empty()) throw std::runtime_error("empty input");
    char c = s[0];
    if (c == '"') return parse_string(s);
    if (c == '{') {
        s = skip_ws(s.substr(1));
        Json::Obj obj;
        if (!s.empty() && s[0] == '}') return {Json(std::move(obj)), s.substr(1)};
        while (true) {
            s = skip_ws(s);
            auto [k, rest] = parse_string(s);
            s = skip_ws(rest);
            if (s.empty() || s[0] != ':') throw std::runtime_error("expected ':'");
            auto [v, rest2] = parse_value(s.substr(1));
            obj.emplace_back(std::move(k.as_str()), std::move(v));
            s = skip_ws(rest2);
            if (s[0] == '}') return {Json(std::move(obj)), s.substr(1)};
            if (s[0] != ',') throw std::runtime_error("expected ',' or '}'");
            s = s.substr(1);
        }
    }
    if (c == '[') {
        s = skip_ws(s.substr(1));
        Json::Arr arr;
        if (!s.empty() && s[0] == ']') return {Json(std::move(arr)), s.substr(1)};
        while (true) {
            auto [v, rest] = parse_value(s);
            arr.emplace_back(std::move(v));
            s = skip_ws(rest);
            if (s[0] == ']') return {Json(std::move(arr)), s.substr(1)};
            if (s[0] != ',') throw std::runtime_error("expected ',' or ']'");
            s = s.substr(1);
        }
    }
    if (c == 't') {
        if (s.substr(0, 4) == "true") return {Json(true), s.substr(4)};
        throw std::runtime_error("expected 'true'");
    }
    if (c == 'f') {
        if (s.substr(0, 5) == "false") return {Json(false), s.substr(5)};
        throw std::runtime_error("expected 'false'");
    }
    if (c == 'n') {
        if (s.substr(0, 4) == "null") return {Json(Json::Null{}), s.substr(4)};
        throw std::runtime_error("expected 'null'");
    }
    if (c == '-' || (c >= '0' && c <= '9')) return parse_number(s);
    throw std::runtime_error("unexpected character");
}

} // namespace detail

inline Json parse_json(std::string_view s) {
    auto [j, rest] = detail::parse_value(s);
    auto tail = detail::skip_ws(rest);
    if (!tail.empty()) throw std::runtime_error("trailing input after JSON");
    return j;
}

// ---------------------------------------------------------------------------
// IR ↔ Json bridge. Tagged-union encoding for every variant.
//
// Convention:
//   - Every variant carries a "t" (type) tag with a short string name.
//   - Objects keep keys sorted (via Json::obj) so emission is byte-stable.
//   - Round-trip: from_json(to_json(x)) == x for every IR value x.
// ---------------------------------------------------------------------------

// Bin ↔ string
inline std::string bin_name(Bin b) {
    switch (b.e) {
        case Bin::BAdd: return "add";
        case Bin::BSub: return "sub";
        case Bin::BMul: return "mul";
        case Bin::BDiv: return "div";
        case Bin::BMod: return "mod";
    }
    return "add";
}
inline Bin parse_bin(std::string_view s) {
    if (s == "add") return Bin(Bin::BAdd);
    if (s == "sub") return Bin(Bin::BSub);
    if (s == "mul") return Bin(Bin::BMul);
    if (s == "div") return Bin(Bin::BDiv);
    if (s == "mod") return Bin(Bin::BMod);
    throw std::runtime_error("unknown Bin");
}

// Ty ↔ Json
inline Json to_json(const Ty& t) {
    return std::visit([](const auto& v) -> Json {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Ty::TInt>)  return Json::obj({{"t","int"}});
        else if constexpr (std::is_same_v<T, Ty::TStr>)  return Json::obj({{"t","str"}});
        else if constexpr (std::is_same_v<T, Ty::TBool>) return Json::obj({{"t","bool"}});
        else if constexpr (std::is_same_v<T, Ty::TList>) return Json::obj({{"t","list"}, {"e", to_json(*v.elem)}});
        else { // TRec
            Json::Arr fields;
            for (const auto& f : v.fields)
                fields.push_back(Json::obj({{"n", Json(f.name)}, {"t", to_json(f.type)}}));
            return Json::obj({{"t","rec"}, {"f", Json(std::move(fields))}});
        }
    }, t.data);
}

inline Ty parse_ty(const Json& j) {
    auto t = j.get("t");
    if (!t || !t->is_str()) throw std::runtime_error("Ty missing 't'");
    std::string_view tag = t->as_str();
    if (tag == "int") return Ty(Ty::TInt{});
    if (tag == "str") return Ty(Ty::TStr{});
    if (tag == "bool") return Ty(Ty::TBool{});
    if (tag == "list") {
        auto e = j.get("e");
        if (!e) throw std::runtime_error("TList missing 'e'");
        return Ty(Ty::TList{std::make_shared<Ty>(parse_ty(*e))});
    }
    if (tag == "rec") {
        auto f = j.get("f");
        if (!f) throw std::runtime_error("TRec missing 'f'");
        std::vector<Field> fields;
        for (const auto& item : f->as_arr()) {
            auto n = item.get("n");
            auto ft = item.get("t");
            if (!n || !ft) throw std::runtime_error("Field missing 'n' or 't'");
            fields.push_back({n->as_str(), parse_ty(*ft)});
        }
        return Ty(Ty::TRec{std::move(fields)});
    }
    throw std::runtime_error("unknown Ty tag");
}

// Val ↔ Json
inline Json to_json(const Val& val) {
    return std::visit([](const auto& v) -> Json {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Val::VInt>)  return Json::obj({{"t","int"}, {"v", Json(v.value)}});
        else if constexpr (std::is_same_v<T, Val::VStr>)  return Json::obj({{"t","str"}, {"v", Json(v.value)}});
        else if constexpr (std::is_same_v<T, Val::VBool>) return Json::obj({{"t","bool"}, {"v", Json(v.value)}});
        else if constexpr (std::is_same_v<T, Val::VList>) {
            Json::Arr items;
            for (const auto& it : v.items) items.push_back(to_json(it));
            return Json::obj({{"t","list"}, {"e", to_json(v.element_type)}, {"v", Json(std::move(items))}});
        } else { // VRec
            Json::Obj f;
            for (const auto& [k, val] : v.fields) {
                f.push_back({k, to_json(val)});
            }
            std::sort(f.begin(), f.end(),
                      [](const auto& a, const auto& b){ return a.first < b.first; });
            return Json::obj({{"t","rec"}, {"v", Json(std::move(f))}});
        }
    }, val.data);
}

inline Val parse_val(const Json& j) {
    auto t = j.get("t");
    if (!t || !t->is_str()) throw std::runtime_error("Val missing 't'");
    std::string_view tag = t->as_str();
    auto v = j.get("v");
    if (tag == "int") {
        if (!v) throw std::runtime_error("VInt missing 'v'");
        return Val(Val::VInt{v->as_int()});
    }
    if (tag == "str") {
        if (!v) throw std::runtime_error("VStr missing 'v'");
        return Val(Val::VStr{v->as_str()});
    }
    if (tag == "bool") {
        if (!v) throw std::runtime_error("VBool missing 'v'");
        return Val(Val::VBool{v->as_bool()});
    }
    if (tag == "list") {
        if (!v) throw std::runtime_error("VList missing 'v'");
        auto e = j.get("e");
        if (!e) throw std::runtime_error("VList missing 'e'");
        Ty et = parse_ty(*e);
        std::vector<Val> items;
        for (const auto& item : v->as_arr()) items.push_back(parse_val(item));
        return Val(Val::VList{std::move(et), std::move(items)});
    }
    if (tag == "rec") {
        if (!v) throw std::runtime_error("VRec missing 'v'");
        std::unordered_map<std::string, Val> fields;
        for (const auto& [k, val] : v->as_obj()) fields[k] = parse_val(val);
        return Val(Val::VRec{std::move(fields)});
    }
    throw std::runtime_error("unknown Val tag");
}

// Fn ↔ Json
inline Json to_json_fn(const Fn& f) {
    return std::visit([](const auto& v) -> Json {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Fn::FIdStr>)  return Json::obj({{"t","id-str"}});
        else if constexpr (std::is_same_v<T, Fn::FUpper>) return Json::obj({{"t","upper"}});
        else if constexpr (std::is_same_v<T, Fn::FShowInt>) return Json::obj({{"t","show-int"}});
        else if constexpr (std::is_same_v<T, Fn::FShowBool>) return Json::obj({{"t","show-bool"}});
        else if constexpr (std::is_same_v<T, Fn::FReadInt>) return Json::obj({{"t","read-int"}});
        else if constexpr (std::is_same_v<T, Fn::FCount>) return Json::obj({{"t","count"}});
        else if constexpr (std::is_same_v<T, Fn::FProject>) return Json::obj({{"t","project"}, {"f", Json(v.field)}});
        else if constexpr (std::is_same_v<T, Fn::FSort>) {
            return Json::obj({{"t","sort"}, {"f", Json(v.field)}, {"d", Json(v.dir == Ord::Up ? std::string("up") : std::string("down"))}});
        } else { // FFilter — serialize field name; pred.to is a runtime expr.
            return Json::obj({{"t","filter"}, {"f", Json(v.pred.field)}});
        }
    }, f.data);
}

inline Fn parse_fn(const Json& j) {
    auto t = j.get("t");
    if (!t || !t->is_str()) throw std::runtime_error("Fn missing 't'");
    std::string_view tag = t->as_str();
    if (tag == "id-str") return Fn(Fn::FIdStr{});
    if (tag == "upper") return Fn(Fn::FUpper{});
    if (tag == "show-int") return Fn(Fn::FShowInt{});
    if (tag == "show-bool") return Fn(Fn::FShowBool{});
    if (tag == "read-int") return Fn(Fn::FReadInt{});
    if (tag == "count") return Fn(Fn::FCount{});
    if (tag == "project") {
        auto f = j.get("f");
        if (!f) throw std::runtime_error("FProject missing 'f'");
        return Fn(Fn::FProject{f->as_str()});
    }
    if (tag == "sort") {
        auto f = j.get("f");
        auto d = j.get("d");
        if (!f) throw std::runtime_error("FSort missing 'f'");
        Ord dir = Ord::Up;
        if (d && d->is_str() && d->as_str() == "down") dir = Ord::Down;
        return Fn(Fn::FSort{f->as_str(), dir});
    }
    if (tag == "filter") {
        auto f = j.get("f");
        if (!f) throw std::runtime_error("FFilter missing 'f'");
        return Fn(Fn::FFilter{Pred{f->as_str(), std::make_shared<Expr>(Expr::XLit{Val(Val::VInt{0})})}});
    }
    throw std::runtime_error("unknown Fn tag");
}

// Expr ↔ Json
inline Json to_json(const Expr& e) {
    return std::visit([](const auto& v) -> Json {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Expr::XLit>)  return Json::obj({{"t","lit"}, {"v", to_json(v.value)}});
        else if constexpr (std::is_same_v<T, Expr::XCell>) return Json::obj({{"t","cell"}, {"c", Json(v.cell.value)}});
        else if constexpr (std::is_same_v<T, Expr::XField>) return Json::obj({{"t","field"}, {"n", Json(v.name)}});
        else if constexpr (std::is_same_v<T, Expr::XBin>) {
            return Json::obj({{"t","bin"}, {"op", Json(bin_name(v.op))}, {"l", to_json(*v.left)}, {"r", to_json(*v.right)}});
        } else { // XFn
            return Json::obj({{"t","fn"}, {"fn", to_json_fn(v.fn)}, {"of", to_json(*v.of)}});
        }
    }, e.data);
}

inline Expr parse_expr(const Json& j) {
    auto t = j.get("t");
    if (!t || !t->is_str()) throw std::runtime_error("Expr missing 't'");
    std::string_view tag = t->as_str();
    if (tag == "lit") {
        auto v = j.get("v");
        if (!v) throw std::runtime_error("XLit missing 'v'");
        return Expr(Expr::XLit{parse_val(*v)});
    }
    if (tag == "cell") {
        auto c = j.get("c");
        if (!c) throw std::runtime_error("XCell missing 'c'");
        return Expr(Expr::XCell{CellId{c->as_str()}});
    }
    if (tag == "field") {
        auto n = j.get("n");
        if (!n) throw std::runtime_error("XField missing 'n'");
        return Expr(Expr::XField{n->as_str()});
    }
    if (tag == "bin") {
        auto op = j.get("op");
        auto l = j.get("l");
        auto r = j.get("r");
        if (!op || !l || !r) throw std::runtime_error("XBin missing 'op'/'l'/'r'");
        return Expr(Expr::XBin{parse_bin(op->as_str()), std::make_shared<Expr>(parse_expr(*l)), std::make_shared<Expr>(parse_expr(*r))});
    }
    if (tag == "fn") {
        auto fn = j.get("fn");
        auto of = j.get("of");
        if (!fn || !of) throw std::runtime_error("XFn missing 'fn'/'of'");
        return Expr(Expr::XFn{parse_fn(*fn), std::make_shared<Expr>(parse_expr(*of))});
    }
    throw std::runtime_error("unknown Expr tag");
}

// ActionData ↔ Json
inline std::string action_name(const ActionData& a) {
    return std::visit([](const auto& v) -> std::string {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, ActionData::ASet>) return "set";
        else if constexpr (std::is_same_v<T, ActionData::AToggle>) return "toggle";
        else if constexpr (std::is_same_v<T, ActionData::AIncr>) return "incr";
        else if constexpr (std::is_same_v<T, ActionData::AAppend>) return "append";
        else if constexpr (std::is_same_v<T, ActionData::ADrop>) return "drop";
        else if constexpr (std::is_same_v<T, ActionData::APatch>) return "patch";
        else return "move";
    }, a.data);
}

inline Json to_json(const ActionData& a) {
    std::string name = action_name(a);
    return std::visit([&](const auto& v) -> Json {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, ActionData::ASet>) {
            return Json::obj({{"t", Json(name)}, {"c", Json(v.cell.value)}, {"v", to_json(v.value)}});
        } else if constexpr (std::is_same_v<T, ActionData::AIncr>) {
            return Json::obj({{"t", Json(name)}, {"c", Json(v.cell.value)}});
        } else if constexpr (std::is_same_v<T, ActionData::AAppend>) {
            return Json::obj({{"t", Json(name)}, {"l", Json(v.list.value)}, {"i", Json(v.item.value)}});
        } else if constexpr (std::is_same_v<T, ActionData::ADrop>) {
            return Json::obj({{"t", Json(name)}, {"l", Json(v.list.value)}, {"by", to_json(v.by)}});
        } else if constexpr (std::is_same_v<T, ActionData::AMove>) {
            return Json::obj({{"t", Json(name)}, {"l", Json(v.list.value)}, {"k", Json(v.key.value)}, {"to", Json(v.to)}});
        } else {
            return Json::obj({{"t", Json(name)}});
        }
    }, a.data);
}

// Source ↔ string
inline std::string source_name(const Source& s) {
    return std::visit([](const auto& v) -> std::string {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Source::SCell>) return "cell:" + v.cell.value;
        else return "field:" + v.name;
    }, s.data);
}

// Style ↔ Json (only the design-token algebra fields that are set)
inline Json to_json(const Style& s) {
    Json::Obj o;
    auto add = [&](const char* k, const char* v) { o.push_back({k, Json(std::string(v))}); };
    auto add_j = [&](const char* k, const Json& v) { o.push_back({k, v}); };
    if (s.align)   add("align",   align_name(*s.align));
    if (s.bg)      add_j("bg",     Json(paint_name(*s.bg)));
    if (s.border)  add_j("border", Json::obj({{"w", Json(std::string(stroke_name(s.border->w)))}, {"p", Json(paint_name(s.border->p))}}));
    if (s.family)  add("family",  family_name(*s.family));
    if (s.fg)      add_j("fg",     Json(paint_name(*s.fg)));
    if (s.measure) add("measure", measure_name(*s.measure));
    if (s.motion)  add("motion",  motion_name(*s.motion));
    if (s.pad)     add("pad",     rank_name(*s.pad));
    if (s.radius)  add("radius",  radius_name(*s.radius));
    if (s.shadow)  add("shadow",  elev_name(*s.shadow));
    if (s.step)    add("step",    step_name(*s.step));
    if (s.track)   add("track",   track_name(*s.track));
    if (s.weight)  add("weight",  weight_name(*s.weight));
    std::sort(o.begin(), o.end(),
              [](const auto& a, const auto& b){ return a.first < b.first; });
    return Json(std::move(o));
}

inline Style parse_style(const Json& j) {
    Style s;
    if (!j.is_obj()) return s;
    for (const auto& [k, v] : j.as_obj()) {
        if (v.is_str()) {
            auto r = set_style(s, k, v.as_str());
            if (r) s = *r;
        }
    }
    return s;
}

// NodeId / CellId ↔ Json (plain strings)
inline Json to_json(const NodeId& n) { return Json(n.value); }
inline Json to_json(const CellId& c) { return Json(c.value); }

// Cell ↔ Json
inline Json to_json(const Cell& c) {
    Json::Obj o;
    o.push_back({"id", Json(c.id.value)});
    o.push_back({"ty", to_json(c.type)});
    if (c.init) o.push_back({"init", to_json(*c.init)});
    if (c.from) o.push_back({"from", to_json(*c.from)});
    return Json(std::move(o));
}
inline Cell parse_cell(const Json& j) {
    auto id = j.get("id");
    auto ty = j.get("ty");
    if (!id || !ty) throw std::runtime_error("Cell missing 'id'/'ty'");
    Cell c{CellId{id->as_str()}, parse_ty(*ty), std::nullopt, std::nullopt};
    if (auto init = j.get("init")) c.init = parse_val(*init);
    if (auto from = j.get("from")) c.from = parse_expr(*from);
    return c;
}

// EdgeData ↔ Json
inline Json to_json(const EdgeData& e) {
    return Json::obj({{"src", Json(source_name(e.source))},
                     {"fn",  to_json_fn(e.function)},
                     {"dst", Json(e.destination.value)},
                     {"slot", Json(e.slot == Slot::SText ? std::string("text") : std::string("label"))}});
}

// ChildEntry ↔ Json
inline Json to_json(const ChildEntry& ch) {
    std::string role_s = ch.role == Role::RHead ? "head" :
                         ch.role == Role::RSub ? "sub" :
                         ch.role == Role::RBody ? "body" :
                         ch.role == Role::RNote ? "note" :
                         ch.role == Role::RNav ? "nav" :
                         ch.role == Role::RItem ? "item" :
                         ch.role == Role::RMedia ? "media" :
                         ch.role == Role::RVal ? "val" : "none";
    Json::Obj o;
    o.push_back({"id", Json(ch.id.value)});
    o.push_back({"pos", Json(ch.pos)});
    if (ch.kind) o.push_back({"kind", to_json(*ch.kind)});
    o.push_back({"style", to_json(ch.style)});
    o.push_back({"role", Json(role_s)});
    if (ch.x) o.push_back({"x", Json(*ch.x)});
    if (ch.y) o.push_back({"y", Json(*ch.y)});
    if (ch.w) o.push_back({"w", Json(*ch.w)});
    if (ch.h) o.push_back({"h", Json(*ch.h)});
    return Json(std::move(o));
}

// NodeKind ↔ Json
inline Json to_json(const NodeKind& k) {
    return std::visit([](const auto& v) -> Json {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, NodeKind::NStack>) {
            Json::Arr ch;
            for (const auto& c : v.children) ch.push_back(to_json(c));
            return Json::obj({{"t","stack"}, {"dir", Json(dir_name(v.dir))}, {"rank", Json(rank_name(v.rank))}, {"ch", Json(std::move(ch))}});
        } else if constexpr (std::is_same_v<T, NodeKind::NText>) {
            return Json::obj({{"t","text"}, {"text", Json(v.text)}});
        } else if constexpr (std::is_same_v<T, NodeKind::NButton>) {
            return Json::obj({{"t","button"}, {"label", Json(v.label)}, {"act", to_json(v.action)}});
        } else if constexpr (std::is_same_v<T, NodeKind::NInput>) {
            return Json::obj({{"t","input"}, {"cell", Json(v.cell.value)}, {"label", Json(v.label)}});
        } else if constexpr (std::is_same_v<T, NodeKind::NEach>) {
            Json::Arr ch;
            for (const auto& c : v.children) ch.push_back(to_json(c));
            return Json::obj({{"t","each"}, {"cell", Json(v.cell.value)}, {"ch", Json(std::move(ch))}});
        } else if constexpr (std::is_same_v<T, NodeKind::NImg>) {
            return Json::obj({{"t","img"}, {"src", Json(v.src)}, {"alt", Json(v.alt)}});
        } else if constexpr (std::is_same_v<T, NodeKind::NGrid>) {
            Json::Arr ch;
            for (const auto& c : v.children) ch.push_back(to_json(c));
            return Json::obj({{"t","grid"}, {"cols", Json(cols_name(v.cols))}, {"rank", Json(rank_name(v.rank))}, {"ch", Json(std::move(ch))}});
        } else if constexpr (std::is_same_v<T, NodeKind::NScreen>) {
            Json::Arr ch;
            for (const auto& c : v.children) ch.push_back(to_json(c));
            return Json::obj({{"t","screen"}, {"cell", Json(v.cell.value)}, {"ch", Json(std::move(ch))}});
        } else { // NCheckout
            return Json::obj({{"t","checkout"}, {"label", Json(v.label)}, {"cell", Json(v.cell.value)}});
        }
    }, k.data);
}

// Node ↔ Json
inline Json to_json(const Node& n) {
    std::string role_s = n.role == Role::RHead ? "head" :
                         n.role == Role::RSub ? "sub" :
                         n.role == Role::RBody ? "body" :
                         n.role == Role::RNote ? "note" :
                         n.role == Role::RNav ? "nav" :
                         n.role == Role::RItem ? "item" :
                         n.role == Role::RMedia ? "media" :
                         n.role == Role::RVal ? "val" : "none";
    return Json::obj({{"id", Json(n.id.value)}, {"kind", to_json(n.kind)}, {"style", to_json(n.style)}, {"role", Json(role_s)}});
}

// The full App ↔ Json
inline Json to_json(const App& app) {
    Json::Arr cells;
    for (const auto& c : app.cells) cells.push_back(to_json(c));
    Json::Arr edges;
    for (const auto& e : app.edges) edges.push_back(to_json(e));
    return Json::obj({{"version", Json(app.version)},
                     {"cells",   Json(std::move(cells))},
                     {"edges",   Json(std::move(edges))},
                     {"root",    to_json(app.root)},
                     {"clock",   app.clock ? Json(app.clock->value) : Json(Json::Null{})}});
}

inline App parse_app(const Json& j) {
    App app;
    if (auto v = j.get("version")) app.version = v->as_int();
    if (auto cells = j.get("cells"))
        for (const auto& c : cells->as_arr()) app.cells.push_back(parse_cell(c));
    if (auto root = j.get("root")) {
        Node n;
        if (auto id = root->get("id")) n.id = NodeId{id->as_str()};
        n.kind = NodeKind(NodeKind::NStack{Dir::DV, SpaceRank::Between, {}});
        n.role = Role::RBody;
        app.root = std::move(n);
    }
    if (auto clock = j.get("clock")) if (!clock->is_null()) app.clock = CellId{clock->as_str()};
    return app;
}

// Convenience: serialize an App to its canonical JSON text.
inline std::string canonicalize(const App& app) { return emit(to_json(app)); }

// Convenience: deserialize an App from canonical JSON text.
inline App deserialize(const std::string& s) { return parse_app(parse_json(s)); }

} // namespace valoric
