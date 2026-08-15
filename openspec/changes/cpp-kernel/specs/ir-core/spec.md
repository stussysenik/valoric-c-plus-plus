# Spec: ir-core — the typed Intermediate Representation

The IR is the single source of truth. Every node, cell, value,
expression, and action lives here. The evaluator is pure: no clock,
no wall time, no mutation.

## Types

### Identity newtypes

```cpp
struct NodeId { std::string value; };
struct CellId { std::string value; };
```

- Same charset as Rust/Haxe: `[a-z][a-z0-9-]{0,63}`, enforced at the
  boundary.
- Separate namespaces: a `NodeId` is never a `CellId`. Passing one
  where the other is expected is a compile error.
- `NodeId("a") == NodeId("a")`. `NodeId("a") != CellId("a")`.

### Closed enums

```cpp
enum class Dir { DH, DV };
enum class Cols { C2, C2, C4, C6 };
enum class SpaceRank { Micro, Inline, Within, GroupPad, Between, Sections, Page };
enum class Ord { Up, Down };
enum class Slot { SText, SLabel };
enum class Role { RHead, RSub, RBody, RNote, RNav, RItem, RMedia, RVal, RNone };
```

No variant is widened without a decision. Every `switch`/`visit`
over a closed enum is exhaustive or it does not compile.

### Types

```cpp
struct Field { std::string name; Ty type; };

enum class Ty { TInt, TStr, TBool, TList(std::shared_ptr<Ty>), TRec(std::vector<Field>) };
```

### Values

```cpp
struct Val {
    struct VInt { int64_t value; };
    struct VStr { std::string value; };
    struct VBool { bool value; };
    struct VList { Ty element_type; std::vector<Val> items; };
    struct VRec { std::unordered_map<std::string, Val> fields; };
    std::variant<VInt, VStr, VBool, VList, VRec> data;
};
```

The payload carries its own type: a mismatched `Val` is
unrepresentable.

### Expressions

```cpp
enum class Bin { BAdd, BSub, BMul, BDiv, BMod };

struct Pred { std::string field; std::shared_ptr<Expr> to; };

enum class Fn {
    FIdStr, FUpper, FShowInt, FShowBool, FReadInt,
    FCount, FProject(std::string), FSort(std::string, Ord), FFilter(Pred)
};

enum class Expr {
    XLit(Val),
    XCell(CellId),
    XField(std::string),
    XBin(Bin, std::shared_ptr<Expr>, std::shared_ptr<Expr>),
    XFn(Fn, std::shared_ptr<Expr>),
};
```

### Actions

```cpp
struct Path { CellId root; std::vector<Step> steps; };
struct AField { std::string name; Expr from; };

enum class Step { PKey(std::string), PField(std::string), PRow };

enum class ActionData {
    ASet(CellId, Val),
    AToggle(Path),
    AIncr(CellId),
    AAppend(CellId, CellId, std::vector<AField>),
    ADrop(CellId, Expr),
    APatch(Path, Val),
    AMove(CellId, CellId, std::string, std::optional<std::string>),
};
```

### Nodes

```cpp
struct ChildEntry {
    NodeId id;
    std::string pos;  // base-62 fractional position
    NodeKind kind;
    Style style;
    Role role;
    std::optional<int64_t> x, y, w, h;
};

enum class NodeKind {
    NStack(Dir, SpaceRank, std::vector<ChildEntry>),
    NText(std::string),
    NButton(std::string, ActionData),
    NInput(CellId, std::string),
    NEach(CellId, std::vector<ChildEntry>),
    NImg(std::string, std::string),
    NGrid(Cols, SpaceRank, std::vector<ChildEntry>),
    NScreen(CellId, std::vector<ChildEntry>),
    NCheckout(std::string, CellId),
};
```

### Cells and edges

```cpp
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
```

### The document

```cpp
struct App {
    int64_t version = 0;  // schema version; exactly 0
    std::vector<Cell> cells;
    std::vector<EdgeData> edges;
    Node root;
    std::optional<CellId> clock;  // time is a value, never a service
};
```

## Constants

- `INT_MAX = 2_147_483_647`
- `INT_MIN = -2_147_483_648`
- `MAX_DEPTH = 4`
- `MAX_EXPR = 8`

## Integer saturation

Arithmetic is done in `double` and clamped to the i32 range so a
result is a function of the data, not the platform — the same trick
the Rust/Haxe kernels use for byte parity.

```cpp
int64_t clamp(double n);
```

- `clamp(2_147_483_647.0) == INT_MAX`
- `clamp(2_147_483_648.0) == INT_MAX` (saturates)
- `clamp(-2_147_483_648.0) == INT_MIN`
- `clamp(-2_147_483_649.0) == INT_MIN` (saturates)

## read_int

Accepted form: one optional leading `-` then one or more ASCII digits
and nothing else. Every other string is 0.

```cpp
int64_t read_int(std::string_view s);
```

- `read_int("0") == 0`
- `read_int("42") == 42`
- `read_int("-7") == -7`
- `read_int("") == 0`
- `read_int("-") == 0`
- `read_int("abc") == 0`
- `read_int("0x10") == 0` (hex prefix refused)
- `read_int(" 5") == 0` (leading whitespace refused)
- `read_int("5 ") == 0` (trailing whitespace refused)

## The evaluator

Pure, total over well-typed documents.

```cpp
Val eval(const Expr& expr,
         const std::unordered_map<CellId, Val>& cells,
         const std::unordered_map<std::string, Val>& fields);

Val apply(const Fn& f, const Val& v);

Checked check(const Fn& f, const Ty& input_type);
```

- `eval` evaluates an expression against the caller's world.
- `apply` computes what a λ computes, stated once.
- `check` type-checks a λ against an input type. Never panics.

## Fractional positions

```cpp
std::string mid(const std::string& a, const std::string& b);
std::string halve(const std::string& b);
std::vector<std::string> spread(size_t n);
```

- `mid("0", "2")` returns a string strictly between `"0"` and `"2"`.
- `spread(n)` returns `n` evenly-spaced two-digit positions in
  ascending order.

## Structural equality

```cpp
bool eq_ty(const Ty& a, const Ty& b);
bool eq_val(const Val& a, const Val& b);
```

## Addressing

```cpp
std::optional<Val> resolve(const Val& root, const std::vector<Step>& steps);
std::optional<Val> patch_in(const Val& root, const std::vector<Step>& steps, const Val& to);
Path bind_row(const Path& p, std::optional<std::string_view> row);
```

## Tests

Every function above has a corresponding test. The test suite
proves behavior parity with the Rust kernel.
