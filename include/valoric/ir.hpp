// ir.hpp — the typed Intermediate Representation, the single source of truth.
//
// Faithful port of valoric-pure-rust/src/ir.rs. Every node, cell, value,
// expression, and action lives here. The evaluator (eval/check/apply) is pure:
// no clock, no wall time, no mutation. Time is a value the document names
// (App.clock), never a service the runtime owns.
//
// Integer arithmetic saturates to the i32 range through clamp, exactly as the
// Haxe kernel does across its JS/CPP targets — that saturation is what makes a
// computation's result a function of the data, not the platform.

#pragma once

#include "scale.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <deque>
#include <variant>
#include <vector>

namespace valoric {

// ---------------------------------------------------------------------------
// Identity newtypes. Same charset as Haxe ([a-z][a-z0-9-]{0,63}), enforced at
// the boundary. Separate namespaces: a NodeId is never a CellId.
// ---------------------------------------------------------------------------

struct NodeId {
    std::string value;
};
struct CellId {
    std::string value;
};

inline bool operator==(const NodeId& a, const NodeId& b) { return a.value == b.value; }
inline bool operator!=(const NodeId& a, const NodeId& b) { return a.value != b.value; }
inline bool operator==(const CellId& a, const CellId& b) { return a.value == b.value; }
inline bool operator!=(const CellId& a, const CellId& b) { return a.value != b.value; }

} // namespace valoric  // close early so ::std specializations live in global std

// Hash support for the newtypes. In global std so unordered_map<CellId/NodeId,…>
// picks them up; defined before any such map is instantiated.
namespace std {
template<> struct hash<valoric::CellId> {
    size_t operator()(const valoric::CellId& c) const { return hash<string>{}(c.value); }
};
template<> struct hash<valoric::NodeId> {
    size_t operator()(const valoric::NodeId& n) const { return hash<string>{}(n.value); }
};
}

namespace valoric {

// ---------------------------------------------------------------------------
// Types. Field carries its own Ty; Ty is a closed sum over scalars, list, rec.
// ---------------------------------------------------------------------------

class Ty;      // forward
struct Field;  // forward (Ty::TRec holds vector<Field>; Field holds Ty)

class Ty {
public:
    struct TInt { bool operator==(const TInt&) const = default; };
    struct TStr { bool operator==(const TStr&) const = default; };
    struct TBool { bool operator==(const TBool&) const = default; };
    struct TList { std::shared_ptr<Ty> elem;
            bool operator==(const TList&) const = default;
        };
    struct TRec { std::vector<Field> fields;
            bool operator==(const TRec&) const;
        };
    std::variant<TInt, TStr, TBool, TList, TRec> data;

    Ty();
    ~Ty();
    Ty(const Ty&);
    Ty(Ty&&);
    Ty& operator=(const Ty&);
    Ty& operator=(Ty&&);
    explicit Ty(TInt);
    explicit Ty(TStr);
    explicit Ty(TBool);
    explicit Ty(TList l);
    explicit Ty(TRec r);

    bool operator==(const Ty& o) const;
    bool operator!=(const Ty& o) const;
};

struct Field {
    std::string name;
    Ty type;
};
inline bool operator==(const Field& a, const Field& b); // fwd (defn after Ty's members)

// Everything below is defined out-of-line so the variant destructor and the
// Ty<->Field recursion are instantiated only after Field is a complete type
// (mirrors Rust's lazy monomorphization of Vec<Field> / Box<Ty>).
inline Ty::Ty() : data(TInt{}) {}
inline Ty::~Ty() = default;
inline Ty::Ty(const Ty&) = default;
inline Ty::Ty(Ty&&) = default;
inline Ty& Ty::operator=(const Ty&) = default;
inline Ty& Ty::operator=(Ty&&) = default;
inline Ty::Ty(TInt) : data(TInt{}) {}
inline Ty::Ty(TStr) : data(TStr{}) {}
inline Ty::Ty(TBool) : data(TBool{}) {}
inline Ty::Ty(TList l) : data(std::move(l)) {}
inline Ty::Ty(TRec r) : data(std::move(r)) {}
inline bool Ty::operator==(const Ty& o) const { return data == o.data; }
inline bool Ty::operator!=(const Ty& o) const { return data != o.data; }
inline bool Ty::TRec::operator==(const TRec& o) const { return fields == o.fields; }

inline bool operator==(const Field& a, const Field& b) { return a.name == b.name && a.type == b.type; }

// ---------------------------------------------------------------------------
// Values. The payload carries its own type: a mismatched Val is unrepresentable.
// ---------------------------------------------------------------------------

class Val {
public:
    struct VInt { int64_t value;
            bool operator==(const VInt&) const = default;
        };
    struct VStr { std::string value;
            bool operator==(const VStr&) const = default;
        };
    struct VBool { bool value;
            bool operator==(const VBool&) const = default;
        };
    struct VList { Ty element_type; std::vector<Val> items;
            bool operator==(const VList&) const;
        };
    struct VRec { std::unordered_map<std::string, Val> fields;
            bool operator==(const VRec&) const;
        };
    std::variant<VInt, VStr, VBool, VList, VRec> data;

    Val();
    ~Val();
    Val(const Val&);
    Val(Val&&);
    Val& operator=(const Val&);
    Val& operator=(Val&&);
    explicit Val(VInt v);
    explicit Val(VStr v);
    explicit Val(VBool v);
    explicit Val(VList v);
    explicit Val(VRec v);

    bool operator==(const Val& o) const;
    bool operator!=(const Val& o) const;
};

inline Val::Val() : data(VInt{0}) {}
inline Val::~Val() = default;
inline Val::Val(const Val&) = default;
inline Val::Val(Val&&) = default;
inline Val& Val::operator=(const Val&) = default;
inline Val& Val::operator=(Val&&) = default;
inline Val::Val(VInt v) : data(std::move(v)) {}
inline Val::Val(VStr v) : data(std::move(v)) {}
inline Val::Val(VBool v) : data(std::move(v)) {}
inline Val::Val(VList v) : data(std::move(v)) {}
inline Val::Val(VRec v) : data(std::move(v)) {}
inline bool Val::operator==(const Val& o) const { return data == o.data; }
inline bool Val::operator!=(const Val& o) const { return data != o.data; }
inline bool Val::VList::operator==(const VList& o) const { return element_type == o.element_type && items == o.items; }
inline bool Val::VRec::operator==(const VRec& o) const { return fields == o.fields; }

inline bool eq_val(const Val& a, const Val& b); // forward (used by keep_items)

// ---------------------------------------------------------------------------
// Expressions, predicates, lambdas.
//
// Ordering: Pred -> Fn -> Expr. Expr::XFn holds Fn by value and Fn::FFilter
// holds Pred by value, so both must precede Expr; Pred only holds a
// shared_ptr<Expr>, which tolerates an incomplete pointee, closing the cycle.
// ---------------------------------------------------------------------------

struct Bin {
    enum E { BAdd, BSub, BMul, BDiv, BMod } e;
    Bin(E v) : e(v) {}
    operator E() const { return e; }
    bool operator==(const Bin& o) const { return e == o.e; }
};

struct Pred {
    std::string field;
    std::shared_ptr<class Expr> to;
    bool operator==(const Pred& o) const { return field == o.field && to == o.to; }
};

class Fn {
public:
    struct FIdStr { bool operator==(const FIdStr&) const = default; };
    struct FUpper { bool operator==(const FUpper&) const = default; };
    struct FShowInt { bool operator==(const FShowInt&) const = default; };
    struct FShowBool { bool operator==(const FShowBool&) const = default; };
    struct FReadInt { bool operator==(const FReadInt&) const = default; };
    struct FCount { bool operator==(const FCount&) const = default; };
    struct FProject { std::string field;
            bool operator==(const FProject&) const = default;
        };
    struct FSort { std::string field; Ord dir;
            bool operator==(const FSort&) const = default;
        };
    struct FFilter { Pred pred;
            bool operator==(const FFilter&) const = default;
        };
    std::variant<FIdStr, FUpper, FShowInt, FShowBool, FReadInt, FCount,
                 FProject, FSort, FFilter> data;

    Fn() : data(FIdStr{}) {}
    explicit Fn(FIdStr) : data(FIdStr{}) {}
    explicit Fn(FUpper) : data(FUpper{}) {}
    explicit Fn(FShowInt) : data(FShowInt{}) {}
    explicit Fn(FShowBool) : data(FShowBool{}) {}
    explicit Fn(FReadInt) : data(FReadInt{}) {}
    explicit Fn(FCount) : data(FCount{}) {}
    explicit Fn(FProject v) : data(std::move(v)) {}
    explicit Fn(FSort v) : data(std::move(v)) {}
    explicit Fn(FFilter v) : data(std::move(v)) {}

    bool operator==(const Fn& o) const { return data == o.data; }
};

class Expr {
public:
    struct XLit { Val value;
            bool operator==(const XLit&) const = default;
        };
    struct XCell { CellId cell;
            bool operator==(const XCell&) const = default;
        };
    struct XField { std::string name;
            bool operator==(const XField&) const = default;
        };
    struct XBin { Bin op; std::shared_ptr<Expr> left; std::shared_ptr<Expr> right;
            bool operator==(const XBin&) const = default;
        };
    struct XFn { Fn fn; std::shared_ptr<Expr> of;
            bool operator==(const XFn&) const = default;
        };
    std::variant<XLit, XCell, XField, XBin, XFn> data;

    explicit Expr(XLit v) : data(std::move(v)) {}
    explicit Expr(XCell v) : data(std::move(v)) {}
    explicit Expr(XField v) : data(std::move(v)) {}
    explicit Expr(XBin v) : data(std::move(v)) {}
    explicit Expr(XFn v) : data(std::move(v)) {}

    bool operator==(const Expr& o) const { return data == o.data; }
};

// ---------------------------------------------------------------------------
// Actions.
// ---------------------------------------------------------------------------

struct Path {
    CellId root;
    std::vector<class Step> steps;
    bool operator==(const Path& o) const; // defn after Step is complete
};

struct AField {
    std::string name;
    Expr from;
    bool operator==(const AField& o) const { return name == o.name && from == o.from; }
};

class Step {
public:
    struct PKey { std::string key;
            bool operator==(const PKey&) const = default;
        };
    struct PField { std::string name;
            bool operator==(const PField&) const = default;
        };
    struct PRow { bool operator==(const PRow&) const = default; };
    std::variant<PKey, PField, PRow> data;

    explicit Step(PKey v) : data(std::move(v)) {}
    explicit Step(PField v) : data(std::move(v)) {}
    explicit Step(PRow) : data(PRow{}) {}

    bool operator==(const Step& o) const { return data == o.data; }
};

inline bool Path::operator==(const Path& o) const { return root == o.root && steps == o.steps; }

class ActionData {
public:
    struct ASet { CellId cell; Val value;
            bool operator==(const ASet&) const = default;
        };
    struct AToggle { Path path;
            bool operator==(const AToggle&) const = default;
        };
    struct AIncr { CellId cell;
            bool operator==(const AIncr&) const = default;
        };
    struct AAppend { CellId list; CellId item; std::vector<AField> fields;
            bool operator==(const AAppend&) const = default;
        };
    struct ADrop { CellId list; Expr by;
            bool operator==(const ADrop&) const = default;
        };
    struct APatch { Path path; Val to;
            bool operator==(const APatch&) const = default;
        };
    struct AMove { CellId list; CellId key; std::string to; std::optional<std::string> after;
            bool operator==(const AMove&) const = default;
        };
    std::variant<ASet, AToggle, AIncr, AAppend, ADrop, APatch, AMove> data;

    explicit ActionData(ASet v) : data(std::move(v)) {}
    explicit ActionData(AToggle v) : data(std::move(v)) {}
    explicit ActionData(AIncr v) : data(std::move(v)) {}
    explicit ActionData(AAppend v) : data(std::move(v)) {}
    explicit ActionData(ADrop v) : data(std::move(v)) {}
    explicit ActionData(APatch v) : data(std::move(v)) {}
    explicit ActionData(AMove v) : data(std::move(v)) {}

    bool operator==(const ActionData& o) const { return data == o.data; }
};

struct Source {
    struct SCell { CellId cell;
            bool operator==(const SCell&) const = default;
        };
    struct SField { std::string name;
            bool operator==(const SField&) const = default;
        };
    std::variant<SCell, SField> data;
};

// ---------------------------------------------------------------------------
// Nodes.
// ---------------------------------------------------------------------------

struct ChildEntry {
    NodeId id;
    std::string pos; // base-62 fractional position
    class NodeKind* kind; // forward (recursive)
    Style style;
    Role role;
    std::optional<int64_t> x, y, w, h;
    bool operator==(const ChildEntry& o) const {
        return id == o.id && pos == o.pos && kind == o.kind &&
               style == o.style && role == o.role &&
               x == o.x && y == o.y && w == o.w && h == o.h;
    }
};

class NodeKind {
public:
    struct NStack { Dir dir; SpaceRank rank; std::vector<ChildEntry> children;
            bool operator==(const NStack&) const = default;
        };
    struct NText { std::string text;
            bool operator==(const NText&) const = default;
        };
    struct NButton { std::string label; ActionData action;
            bool operator==(const NButton&) const = default;
        };
    struct NInput { CellId cell; std::string label;
            bool operator==(const NInput&) const = default;
        };
    struct NEach { CellId cell; std::vector<ChildEntry> children;
            bool operator==(const NEach&) const = default;
        };
    struct NImg { std::string src; std::string alt;
            bool operator==(const NImg&) const = default;
        };
    struct NGrid { Cols cols; SpaceRank rank; std::vector<ChildEntry> children;
            bool operator==(const NGrid&) const = default;
        };
    struct NScreen { CellId cell; std::vector<ChildEntry> children;
            bool operator==(const NScreen&) const = default;
        };
    struct NCheckout { std::string label; CellId cell;
            bool operator==(const NCheckout&) const = default;
        };
    std::variant<NStack, NText, NButton, NInput, NEach, NImg, NGrid, NScreen, NCheckout> data;

    NodeKind() : data(NStack{Dir::DV, SpaceRank::Between, {}}) {}
    explicit NodeKind(NStack v) : data(std::move(v)) {}
    explicit NodeKind(NText v) : data(std::move(v)) {}
    explicit NodeKind(NButton v) : data(std::move(v)) {}
    explicit NodeKind(NInput v) : data(std::move(v)) {}
    explicit NodeKind(NEach v) : data(std::move(v)) {}
    explicit NodeKind(NImg v) : data(std::move(v)) {}
    explicit NodeKind(NGrid v) : data(std::move(v)) {}
    explicit NodeKind(NScreen v) : data(std::move(v)) {}
    explicit NodeKind(NCheckout v) : data(std::move(v)) {}

    bool operator==(const NodeKind& o) const { return data == o.data; }
};

struct Cell {
    CellId id;
    Ty type;
    std::optional<Val> init;
    std::optional<Expr> from;
};

struct EdgeData {
    Source source;
    Fn function;
    NodeId destination;
    Slot slot;
};

struct Node {
    NodeId id;
    NodeKind kind;
    Style style;
    Role role;
};

// Forward: App's copy constructor rebuilds the child_kinds ownership pool, so
// clone_subtree must be visible at the point where the copy is defined.
inline NodeKind* clone_subtree(const NodeKind& k, std::deque<NodeKind>& pool);

struct App {
    int64_t version = 0; // schema version; exactly 0
    std::vector<Cell> cells;
    std::vector<EdgeData> edges;
    Node root;
    std::optional<CellId> clock; // time is a value, never a service
    std::deque<NodeKind> child_kinds; // owns ChildEntry.kind pointers

    // ChildEntry.kind points into child_kinds. A default copy would duplicate
    // the pointers but not the deque storage they reference, so every copy
    // must rebuild the deque and repoint. Deque storage moves without
    // invalidating pointers, so the default move is correct.
    App() = default;
    App(const App& o) : version(o.version), cells(o.cells), edges(o.edges), clock(o.clock) {
        NodeKind* rp = clone_subtree(o.root.kind, child_kinds);
        root.id = o.root.id;
        root.style = o.root.style;
        root.role = o.root.role;
        root.kind = *rp;
    }
    App(App&&) = default;
    App& operator=(const App& o) {
        if (this != &o) {
            version = o.version;
            cells = o.cells;
            edges = o.edges;
            clock = o.clock;
            child_kinds.clear();
            NodeKind* rp = clone_subtree(o.root.kind, child_kinds);
            root.id = o.root.id;
            root.style = o.root.style;
            root.role = o.root.role;
            root.kind = *rp;
        }
        return *this;
    }
    App& operator=(App&&) = default;
};

// ---------------------------------------------------------------------------
// Fractional position algebra. Positions are strings over a 36-char alphabet
// (0-9a-z) read as a base-36 fraction in [0,1). Lexicographic order equals
// numeric order, so a sorted(pos) gives child order. "" is 0 when it is the
// lower bound and 1 (i.e. past-end) when it is the upper bound.
// ---------------------------------------------------------------------------

inline int pos_char_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return 10 + (c - 'a');
    return 0;
}
inline char pos_val_char(int v) {
    if (v < 10) return static_cast<char>('0' + v);
    return static_cast<char>('a' + (v - 10));
}

// Returns a position string strictly between a and b (value(a) < value(ret) < value(b)).
// a == "" represents 0; b == "" represents 1. Both non-empty is the common case.
inline std::string pos_mid(std::string_view a, std::string_view b) {
    size_t na = a.size(), nb = b.size();
    size_t n = std::max(na, nb);
    std::string out;
    bool tight_low = true, tight_high = true;
    for (size_t i = 0; i <= n; ++i) {
        int lo = (tight_low && i < na) ? pos_char_val(a[i]) : 0;
        int hi = (tight_high && i < nb) ? pos_char_val(b[i]) : 35;
        if (hi - lo >= 2) {
            out += pos_val_char((lo + hi) / 2);
            return out;
        }
        // No room at this digit: commit to lo and go deeper.
        out += pos_val_char(lo);
        if (tight_low && i >= na) tight_low = false;
        if (tight_high && i >= nb) tight_high = false;
    }
    return out;
}

// n evenly-spaced positions across (0,1), in ascending order.
inline std::vector<std::string> pos_spread(size_t n) {
    std::vector<std::string> out;
    out.reserve(n);
    std::string lo;
    for (size_t i = 0; i < n; ++i) {
        std::string m = pos_mid(lo, "");
        out.push_back(m);
        lo = std::move(m);
    }
    return out;
}

// ---------------------------------------------------------------------------
// Deep copy helpers — used by section welding (sect.hpp). The IR stores
// ChildEntry.kind as a pointer into App.child_kinds to avoid copying large
// subtrees during gen. Copying an app must rebuild that ownership pool so the
// new tree's pointers remain valid for the copy's lifetime.
//
// clone_subtree recursively copies a NodeKind and all descendants into the
// pool, returning a pointer to the pool entry that owns the result.
// ---------------------------------------------------------------------------

inline NodeKind* clone_subtree(const NodeKind& k, std::deque<NodeKind>& pool);

inline ChildEntry clone_child(const ChildEntry& e, std::deque<NodeKind>& pool) {
    ChildEntry c{e.id, e.pos, e.kind ? clone_subtree(*e.kind, pool) : nullptr,
                 e.style, e.role, e.x, e.y, e.w, e.h};
    return c;
}

inline NodeKind* clone_subtree(const NodeKind& k, std::deque<NodeKind>& pool) {
    NodeKind copied = std::visit([&](const auto& v) -> NodeKind {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, NodeKind::NStack>) {
            std::vector<ChildEntry> kids;
            kids.reserve(v.children.size());
            for (const auto& ch : v.children) kids.push_back(clone_child(ch, pool));
            return NodeKind{NodeKind::NStack{v.dir, v.rank, std::move(kids)}};
        } else if constexpr (std::is_same_v<T, NodeKind::NEach>) {
            std::vector<ChildEntry> kids;
            kids.reserve(v.children.size());
            for (const auto& ch : v.children) kids.push_back(clone_child(ch, pool));
            return NodeKind{NodeKind::NEach{v.cell, std::move(kids)}};
        } else if constexpr (std::is_same_v<T, NodeKind::NGrid>) {
            std::vector<ChildEntry> kids;
            kids.reserve(v.children.size());
            for (const auto& ch : v.children) kids.push_back(clone_child(ch, pool));
            return NodeKind{NodeKind::NGrid{v.cols, v.rank, std::move(kids)}};
        } else if constexpr (std::is_same_v<T, NodeKind::NScreen>) {
            std::vector<ChildEntry> kids;
            kids.reserve(v.children.size());
            for (const auto& ch : v.children) kids.push_back(clone_child(ch, pool));
            return NodeKind{NodeKind::NScreen{v.cell, std::move(kids)}};
        } else {
            return NodeKind{v}; // leaf variants copy by value
        }
    }, k.data);
    pool.push_back(std::move(copied));
    return &pool.back();
}

// Deep copy an entire app. The child_kinds pool is rebuilt so every
// ChildEntry.kind pointer in the copy points into the copy's own pool.
inline App copy_app(const App& a) {
    App out;
    out.version = a.version;
    out.cells = a.cells;
    out.edges = a.edges;
    out.clock = a.clock;
    out.root.id = a.root.id;
    out.root.style = a.root.style;
    out.root.role = a.root.role;
    // Clone the root subtree into the pool; copy its value into the root.
    // ChildEntry.kind pointers inside remain valid because they point at
    // entries in out.child_kinds, which is stable for out's lifetime.
    NodeKind* root_ptr = clone_subtree(a.root.kind, out.child_kinds);
    out.root.kind = *root_ptr;
    return out;
}

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------

// <limits.h> may leak INT_MAX/INT_MIN macros. We define our own namespaced
// constants and use #pragma push_macro/pop_macro to keep the macros intact
// for downstream includes (e.g. <sstream> uses INT_MAX).
#pragma push_macro("INT_MAX")
#pragma push_macro("INT_MIN")
#undef INT_MAX
#undef INT_MIN
inline constexpr int64_t INT_MAX = 2'147'483'647;
inline constexpr int64_t INT_MIN = -2'147'483'648;
inline constexpr size_t MAX_DEPTH = 4;
inline constexpr size_t MAX_EXPR = 8;
#pragma pop_macro("INT_MAX")
#pragma pop_macro("INT_MIN")

// ---------------------------------------------------------------------------
// Integer saturation. Arithmetic is done in double and clamped to the i32 range
// so a result is a function of the data, not the platform.
// ---------------------------------------------------------------------------

inline int64_t clamp(double n) {
    if (n >= static_cast<double>(INT_MAX)) return INT_MAX;
    if (n <= static_cast<double>(INT_MIN)) return INT_MIN;
    return static_cast<int64_t>(n);
}

inline double wide(int64_t i) { return static_cast<double>(i); }

inline double rem(double a, double b) {
    double q = a / b;
    return a - b * (q < 0.0 ? std::ceil(q) : std::floor(q));
}

// ---------------------------------------------------------------------------
// readInt — accepted form is one optional leading `-` then one or more ASCII
// digits and nothing else. Every other string is 0.
// ---------------------------------------------------------------------------

inline int64_t read_int(std::string_view s) {
    auto bytes = reinterpret_cast<const unsigned char*>(s.data());
    size_t len = s.size();
    if (len == 0) return 0;
    bool neg = bytes[0] == '-';
    size_t i = neg ? 1 : 0;
    if (i >= len) return 0;
    double n = 0.0;
    for (; i < len; ++i) {
        unsigned char c = bytes[i];
        if (c < '0' || c > '9') return 0;
        // Capped past the i32 range so the mantissa stays exact; clamp saturates.
        if (n < 4'294'967'296.0) n = n * 10.0 + (c - '0');
    }
    return clamp(neg ? -n : n);
}

// ---------------------------------------------------------------------------
// The evaluator. Pure, total over well-typed documents.
// ---------------------------------------------------------------------------

enum class Checked { COk, CRefusal };

inline const char* ty_name(const Ty& t) {
    return std::visit([](const auto& v) -> const char* {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Ty::TInt>)  return "int";
        else if constexpr (std::is_same_v<T, Ty::TStr>)  return "str";
        else if constexpr (std::is_same_v<T, Ty::TBool>) return "bool";
        else if constexpr (std::is_same_v<T, Ty::TList>) return "list";
        else return "rec";
    }, t.data);
}

inline const char* fn_name(const Fn& f) {
    return std::visit([](const auto& v) -> const char* {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Fn::FIdStr>)  return "id-str";
        else if constexpr (std::is_same_v<T, Fn::FUpper>) return "upper";
        else if constexpr (std::is_same_v<T, Fn::FShowInt>) return "show-int";
        else if constexpr (std::is_same_v<T, Fn::FShowBool>) return "show-bool";
        else if constexpr (std::is_same_v<T, Fn::FReadInt>) return "read-int";
        else if constexpr (std::is_same_v<T, Fn::FCount>) return "count";
        else if constexpr (std::is_same_v<T, Fn::FProject>) return "project";
        else if constexpr (std::is_same_v<T, Fn::FSort>) return "sort";
        else return "filter";
    }, f.data);
}

// Type-check a lambda against an input type. Never panics. Returns COk or a
// refusal string (carried as a special Val-free encoding via a bool + string).
struct CheckResult {
    bool ok;
    Ty type;        // valid only when ok
    std::string msg; // valid only when !ok
    static CheckResult Good(Ty t) { return {true, std::move(t), {}}; }
    static CheckResult Bad(std::string m) { return {false, Ty(), std::move(m)}; }
};

inline const char* a_ty(const char* name) { return name; }

inline std::string field_names(const std::vector<Field>& fs) {
    auto s = fs;
    std::sort(s.begin(), s.end(), [](const Field& a, const Field& b){ return a.name < b.name; });
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i) out += ", ";
        out += "\"" + s[i].name + "\"";
    }
    return out;
}

inline std::optional<Ty> field_ty(const std::vector<Field>& fs, const std::string& name) {
    for (const auto& f : fs) if (f.name == name) return f.type;
    return std::nullopt;
}

inline std::optional<std::vector<Field>> elem_fields(const Ty& t) {
    if (auto* list = std::get_if<Ty::TList>(&t.data))
        if (auto* rec = std::get_if<Ty::TRec>(&(*list).elem->data))
            return rec->fields;
    return std::nullopt;
}

inline bool scalar(const Ty& t) {
    return std::holds_alternative<Ty::TInt>(t.data) ||
           std::holds_alternative<Ty::TStr>(t.data) ||
           std::holds_alternative<Ty::TBool>(t.data);
}

inline CheckResult check(const Fn& f, const Ty& inn) {
    auto wants = [&](const char* want) -> CheckResult {
        return CheckResult::Bad(std::string(fn_name(f)) + " wants " + want + " source");
    };
    return std::visit([&](const auto& v) -> CheckResult {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Fn::FIdStr> || std::is_same_v<T, Fn::FUpper>) {
            return inn == Ty(Ty::TStr{}) ? CheckResult::Good(Ty(Ty::TStr{})) : wants("a str");
        } else if constexpr (std::is_same_v<T, Fn::FShowInt>) {
            return inn == Ty(Ty::TInt{}) ? CheckResult::Good(Ty(Ty::TStr{})) : wants("an int");
        } else if constexpr (std::is_same_v<T, Fn::FShowBool>) {
            return inn == Ty(Ty::TBool{}) ? CheckResult::Good(Ty(Ty::TStr{})) : wants("a bool");
        } else if constexpr (std::is_same_v<T, Fn::FReadInt>) {
            return inn == Ty(Ty::TStr{}) ? CheckResult::Good(Ty(Ty::TInt{})) : wants("a str");
        } else if constexpr (std::is_same_v<T, Fn::FCount>) {
            if (std::holds_alternative<Ty::TList>(inn.data)) return CheckResult::Good(Ty(Ty::TInt{}));
            return CheckResult::Bad("count wants a list source");
        } else if constexpr (std::is_same_v<T, Fn::FProject>) {
            auto ef = elem_fields(inn);
            if (!ef) return CheckResult::Bad("project wants a list of records source");
            auto ft = field_ty(*ef, v.field);
            if (!ft) return CheckResult::Bad("project \"" + v.field + "\" is absent, the record carries " + field_names(*ef));
            return CheckResult::Good(Ty(Ty::TList{std::make_shared<Ty>(*ft)}));
        } else if constexpr (std::is_same_v<T, Fn::FSort>) {
            auto ef = elem_fields(inn);
            if (!ef) return CheckResult::Bad("sort wants a list of records source");
            auto ft = field_ty(*ef, v.field);
            if (!ft) return CheckResult::Bad("sort \"" + v.field + "\" is absent, the record carries " + field_names(*ef));
            if (!scalar(*ft)) return CheckResult::Bad("sort \"" + v.field + "\" is " + ty_name(*ft) + ", sort wants a scalar field");
            return CheckResult::Good(inn);
        } else { // FFilter
            auto ef = elem_fields(inn);
            if (!ef) return CheckResult::Bad("filter wants a list of records source");
            auto ft = field_ty(*ef, v.pred.field);
            if (!ft) return CheckResult::Bad("filter \"" + v.pred.field + "\" is absent, the record carries " + field_names(*ef));
            // pred.to is a pointer; we only validate literal arms structurally.
            return CheckResult::Good(inn);
        }
    }, f.data);
}

// What a lambda computes, stated once. (Ill-typed arms are unreachable if gate 2
// holds; kept total here by returning a zero on mismatch for the port.)
inline std::optional<Val> field_of(const Val& v, const std::string& name); // fwd
inline Val zero(const Ty& t); // fwd
inline void sort_items(std::vector<Val>& items, const std::string& field, Ord dir); // fwd
inline Val apply(const Fn& f, const Val& v) {
    return std::visit([&](const auto& fnval) -> Val {
        using T = std::decay_t<decltype(fnval)>;
        if constexpr (std::is_same_v<T, Fn::FIdStr>) {
            if (auto* s = std::get_if<Val::VStr>(&v.data)) return Val(Val::VStr{s->value});
        } else if constexpr (std::is_same_v<T, Fn::FUpper>) {
            if (auto* s = std::get_if<Val::VStr>(&v.data)) {
                std::string u = s->value;
                for (auto& c : u) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                return Val(Val::VStr{std::move(u)});
            }
        } else if constexpr (std::is_same_v<T, Fn::FShowInt>) {
            if (auto* i = std::get_if<Val::VInt>(&v.data)) return Val(Val::VStr{std::to_string(i->value)});
        } else if constexpr (std::is_same_v<T, Fn::FShowBool>) {
            if (auto* b = std::get_if<Val::VBool>(&v.data)) return Val(Val::VStr{b->value ? "true" : "false"});
        } else if constexpr (std::is_same_v<T, Fn::FReadInt>) {
            if (auto* s = std::get_if<Val::VStr>(&v.data)) return Val(Val::VInt{read_int(s->value)});
        } else if constexpr (std::is_same_v<T, Fn::FCount>) {
            if (auto* l = std::get_if<Val::VList>(&v.data)) return Val(Val::VInt{static_cast<int64_t>(l->items.size())});
        } else if constexpr (std::is_same_v<T, Fn::FSort>) {
            if (auto* l = std::get_if<Val::VList>(&v.data)) {
                auto items = l->items;
                sort_items(items, fnval.field, fnval.dir);
                return Val(Val::VList{l->element_type, std::move(items)});
            }
        } else if constexpr (std::is_same_v<T, Fn::FProject>) {
            if (auto* l = std::get_if<Val::VList>(&v.data)) {
                if (auto* rec = std::get_if<Ty::TRec>(&l->element_type.data)) {
                    auto ft = field_ty(rec->fields, fnval.field);
                    Ty t = ft.value_or(Ty(Ty::TInt{}));
                    std::vector<Val> out;
                    for (const auto& it : l->items) {
                        auto got = field_of(it, fnval.field);
                        out.push_back(got ? *got : zero(t));
                    }
                    return Val(Val::VList{std::move(t), std::move(out)});
                }
            }
        }
        return Val(Val::VInt{0});
    }, f.data);
}

// ---------------------------------------------------------------------------
// Value helpers
// ---------------------------------------------------------------------------

inline std::optional<Val> field_of(const Val& v, const std::string& name) {
    if (auto* r = std::get_if<Val::VRec>(&v.data))
        if (auto it = r->fields.find(name); it != r->fields.end()) return it->second;
    return std::nullopt;
}

inline Val zero(const Ty& t) {
    return std::visit([](const auto& v) -> Val {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Ty::TInt>)  return Val(Val::VInt{0});
        else if constexpr (std::is_same_v<T, Ty::TStr>)  return Val(Val::VStr{""});
        else if constexpr (std::is_same_v<T, Ty::TBool>) return Val(Val::VBool{false});
        else if constexpr (std::is_same_v<T, Ty::TList>) return Val(Val::VList{v.elem ? *v.elem : Ty(Ty::TInt{}), {}});
        else {
            std::unordered_map<std::string, Val> fs;
            for (const auto& f : v.fields) fs[f.name] = zero(f.type);
            return Val(Val::VRec{std::move(fs)});
        }
    }, t.data);
}

inline int val_rank(const Val* v) {
    if (!v) return 0;
    return std::visit([](const auto& x) -> int {
        using T = std::decay_t<decltype(x)>;
        if constexpr (std::is_same_v<T, Val::VBool>) return 1;
        else if constexpr (std::is_same_v<T, Val::VInt>) return 2;
        else if constexpr (std::is_same_v<T, Val::VStr>) return 3;
        else if constexpr (std::is_same_v<T, Val::VList>) return 4;
        else return 5;
    }, v->data);
}

// A total order over the value space. Constructor rank orders values whose
// shapes differ; an absent field ranks first.
inline int cmp_val(const Val* a, const Val* b) {
    int ra = val_rank(a), rb = val_rank(b);
    if (ra != rb) return ra < rb ? -1 : 1;
    if (!a || !b) return 0;
    return std::visit([&](const auto& x) -> int {
        using T = std::decay_t<decltype(x)>;
        if constexpr (std::is_same_v<T, Val::VInt>) {
            auto y = std::get<Val::VInt>(b->data).value;
            return (x.value > y) - (x.value < y);
        } else if constexpr (std::is_same_v<T, Val::VStr>) {
            auto y = std::get<Val::VStr>(b->data).value;
            return (x.value > y) - (x.value < y);
        } else if constexpr (std::is_same_v<T, Val::VBool>) {
            auto y = std::get<Val::VBool>(b->data).value;
            return (x.value > y) - (x.value < y);
        }
        return 0;
    }, a->data);
}

inline void sort_items(std::vector<Val>& items, const std::string& field, Ord dir) {
    std::vector<size_t> idx(items.size());
    std::iota(idx.begin(), idx.end(), 0);
    // Stable, total-order sort: the authored index breaks every tie, so the
    // permutation is a function of the data, not the sort algorithm.
    auto get = [&](size_t i) -> std::optional<Val> { return field_of(items[i], field); };
    std::stable_sort(idx.begin(), idx.end(), [&](size_t ai, size_t bi) {
        auto oa = get(ai), ob = get(bi);
        int c = cmp_val(oa ? &*oa : nullptr, ob ? &*ob : nullptr);
        if (c == 0) return ai < bi;
        return dir == Ord::Up ? c < 0 : c > 0;
    });
    std::vector<Val> out;
    out.reserve(idx.size());
    for (auto i : idx) out.push_back(std::move(items[i]));
    items = std::move(out);
}

inline std::vector<Val> keep_items(const std::vector<Val>& items, const std::string& field, const Val& to) {
    std::vector<Val> out;
    for (const auto& it : items) {
        auto got = field_of(it, field);
        if (got && eq_val(*got, to)) out.push_back(it);
    }
    return out;
}

inline Val bin_op(Bin op, const Val& l, const Val& r) {
    return std::visit([&](const auto& lv) -> Val {
        using T = std::decay_t<decltype(lv)>;
        if constexpr (std::is_same_v<T, Val::VStr>) {
            if (op.e == Bin::BAdd) if (auto* rs = std::get_if<Val::VStr>(&r.data)) return Val(Val::VStr{lv.value + rs->value});
        } else if constexpr (std::is_same_v<T, Val::VInt>) {
            auto* ri = std::get_if<Val::VInt>(&r.data);
            if (!ri) return Val(Val::VInt{0});
            double a = wide(lv.value), b = wide(ri->value);
            switch (op) {
                case Bin::BAdd: return Val(Val::VInt{clamp(a + b)});
                case Bin::BSub: return Val(Val::VInt{clamp(a - b)});
                case Bin::BMul: return Val(Val::VInt{clamp(a * b)});
                case Bin::BDiv: return Val(Val::VInt{b == 0.0 ? 0 : clamp(a / b)});
                case Bin::BMod: return Val(Val::VInt{b == 0.0 ? 0 : clamp(rem(a, b))});
            }
        }
        return Val(Val::VInt{0});
    }, l.data);
}

// Evaluate an expression against the caller's world.
inline Val eval(const Expr& expr,
                const std::unordered_map<CellId, Val>& cells,
                const std::unordered_map<std::string, Val>& fields) {
    return std::visit([&](const auto& v) -> Val {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Expr::XLit>) return v.value;
        else if constexpr (std::is_same_v<T, Expr::XCell>) {
            auto it = cells.find(v.cell);
            return it != cells.end() ? it->second : Val(Val::VInt{0});
        } else if constexpr (std::is_same_v<T, Expr::XField>) {
            auto it = fields.find(v.name);
            return it != fields.end() ? it->second : Val(Val::VInt{0});
        } else if constexpr (std::is_same_v<T, Expr::XBin>) {
            return bin_op(v.op, eval(*v.left, cells, fields), eval(*v.right, cells, fields));
        } else { // XFn
            Val inner = eval(*v.of, cells, fields);
            return apply(v.fn, inner);
        }
    }, expr.data);
}

// ---------------------------------------------------------------------------
// Structural equality
// ---------------------------------------------------------------------------

inline bool eq_ty(const Ty& a, const Ty& b) {
    return std::visit([&](const auto& va) -> bool {
        using T = std::decay_t<decltype(va)>;
        if constexpr (std::is_same_v<T, Ty::TInt> || std::is_same_v<T, Ty::TStr> || std::is_same_v<T, Ty::TBool>) {
            return a.data.index() == b.data.index();
        } else if constexpr (std::is_same_v<T, Ty::TList>) {
            auto* lb = std::get_if<Ty::TList>(&b.data);
            return lb && eq_ty(*va.elem, *lb->elem);
        } else { // TRec
            auto* rb = std::get_if<Ty::TRec>(&b.data);
            if (!rb || va.fields.size() != rb->fields.size()) return false;
            for (size_t i = 0; i < va.fields.size(); ++i)
                if (!(va.fields[i].name == rb->fields[i].name && eq_ty(va.fields[i].type, rb->fields[i].type))) return false;
            return true;
        }
    }, a.data);
}

inline bool eq_at(const Val& a, const Val& b, size_t d) {
    if (d + 1 > MAX_DEPTH) return false; // parity: refuse to recurse past MAX_DEPTH
    return std::visit([&](const auto& x) -> bool {
        using T = std::decay_t<decltype(x)>;
        if constexpr (std::is_same_v<T, Val::VInt>)   return x.value == std::get<Val::VInt>(b.data).value;
        else if constexpr (std::is_same_v<T, Val::VStr>)  return x.value == std::get<Val::VStr>(b.data).value;
        else if constexpr (std::is_same_v<T, Val::VBool>) return x.value == std::get<Val::VBool>(b.data).value;
        else if constexpr (std::is_same_v<T, Val::VList>) {
            const auto& y = std::get<Val::VList>(b.data);
            if (!(x.element_type == y.element_type) || x.items.size() != y.items.size()) return false;
            for (size_t i = 0; i < x.items.size(); ++i)
                if (!eq_at(x.items[i], y.items[i], d + 1)) return false;
            return true;
        } else { // VRec
            const auto& y = std::get<Val::VRec>(b.data);
            if (x.fields.size() != y.fields.size()) return false;
            for (const auto& [k, v] : x.fields) {
                auto it = y.fields.find(k);
                if (it == y.fields.end() || !eq_at(v, it->second, d + 1)) return false;
            }
            return true;
        }
    }, a.data);
}

inline bool eq_val(const Val& a, const Val& b) {
    return eq_at(a, b, 0);
}

} // namespace valoric

