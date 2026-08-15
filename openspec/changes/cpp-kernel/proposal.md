# Proposal: cpp-kernel — the Valoric kernel in C++20

> **For:** VISION-LOCK.md §2, §6 — the bounded production set names Rust
> the durable kernel. This change ports that kernel to C++20, faithful to
> the proven Rust reference at `~/Desktop/valoric-pure-rust/`, with
> multi-platform generation from day one.

## Why

The Valoric kernel is proven in Rust. A C++ port gives us:

1. **Native performance** on platforms where Rust is not the default —
   game engines (Unreal, Unity plugins), embedded, iOS/Android native
   modules, Python/Ruby/Node extensions via FFI.
2. **Multi-platform generation from day one** — the emit seam's
   `Target` interface means adding a new output format (HTML, React,
   Vue, Flutter, SwiftUI) is a new `Target` impl, never a core change.
3. **Broader toolchain compatibility** — C++ compiles everywhere,
   ships everywhere, and is the lingua franca of performance-critical
   software.
4. **A third independent implementation** — three implementations
   (Haxe, Rust, C++) of the same spec make drift detectable. A bug
   that appears in one but not the others is a spec bug, not a
   code bug.

The port is **faithful**, not creative. Every type, function, and
invariant maps to a Rust equivalent. Behavior parity against the
Rust kernel is the primary gate.

## What Changes

### Core modules (header-only under `include/valoric/`)

- `ir.hpp` — the typed Intermediate Representation. The 9 `NodeKind`
  variants, the 7 `ActionData` variants, the value/type lattice,
  `Cell`, `EdgeData`, `Node`, `App`. Closed `std::variant` types;
  strong newtypes for `NodeId`/`CellId` so a cell is never passed
  where a node is expected.
- `canonical.hpp` — byte-stable, integer-only JSON serialization.
  Deterministic (sorted keys, no whitespace, fixed escaping).
  The same canonical form the Rust kernel produces.
- `scale.hpp` — the closed design-token algebra. `Style` as data,
  composition functions (`tighter`, `looser`, `smaller`, `larger`,
  `soften`), refusal rendering. No public pixel values — emission
  writes `var()` refs only.
- `eval.hpp` — the pure evaluator. `eval`, `apply`, `bin_op`,
  `check`, integer saturation to the i32 range. Total over
  well-typed documents.
- `emit.hpp` — the emit seam. `Target` abstract class with one
  method per `NodeKind` (9) and `ActionData` (7). The exhaustive
  walk is a free function `emit_app()`. Adding a `NodeKind` breaks
  every `Target` impl at compile time.
- `gen.hpp` — the generation pipeline. `generate_from_prompt()`,
  `create_blank_doc()`, `render_ir_to_html()`, diffing.

### Multi-platform targets (`include/valoric/targets/`)

- `html.hpp` — HTML output. Token-driven markup with `var()` refs,
  semantic roles, type-step classes.
- `react.hpp` — React/JSX output. The same IR, a different
  spelling. Proves the multi-platform claim: two targets, one walk.

### CLI shell (`src/shell.cpp`)

- `valoric-shell generate <prompt> [-o FILE]` — prompt -> IR -> emit -> file
- `valoric-shell emit <doc.json> [-o FILE]` — IR JSON -> emit -> file
- `valoric-shell inspect <prompt>` — IR summary
- `valoric-shell blank [-o FILE]` — blank document
- `valoric-shell diff <a.json> <b.json>` — IR diff
- `valoric-shell registry` — list registered targets

### Build system

- `CMakeLists.txt` — C++20, header-only library + shell binary + tests.

### Tests (`tests/`)

- IR: read_int parity, clamp saturation, arithmetic saturation,
  lambda application, sort stability, structural equality,
  patch/resolve, fractional midpoints.
- Canonical: deterministic serialization, integer-only refusal,
  round-trip.
- Eval: expression evaluation, type-check refusals.
- Emit: walk exhaustiveness (a probe target records which
  methods the walk invokes).
- Gen: generator produces valid IR for each prompt class.

## Dependencies

- **The Rust kernel** at `~/Desktop/valoric-pure-rust/` — the
  proven reference. Every behavior maps to a Rust equivalent.
- **C++20** — `std::variant`, `std::visit`, `std::optional`,
  concepts.
- **No external dependencies** — the core is header-only and
  dependency-free. A JSON library is not needed; the canonical
  form is simple enough to parse/serialize directly.

## Non-goals

- **Not a rewrite of the Rust kernel.** The Rust kernel stays
  the reference. This is a faithful port.
- **Not the Haxe GUI.** Haxe owns the GUI (VISION-LOCK §2).
  This is the kernel and the headless compiler.
- **Not a web server.** The server is a relay and a cache,
  never the source of truth (CLAUDE.md §3). The kernel is
  local-first.
- **Not all emit targets.** v0.1.0 ships HTML + React. Vue,
  Flutter, SwiftUI are later changes — each a new `Target`
  impl, never a core change.
- **Not multiplayer.** Convergence is a property test on the
  fold, not a networked feature.

## Success criteria

- `cmake --build .` exits 0 on a clean tree.
- `./valoric-shell generate "a todo app" -o out.html` produces
  valid HTML.
- `./valoric-shell emit doc.json -o out.html` round-trips IR
  through JSON and emits byte-identically to the Rust kernel's
  `emit` command for the same IR.
- `./valoric-shell registry` lists `html` and `react` targets.
- `./test_valoric` exits 0 — every test in the suite passes.
- The HTML and React targets emit the same IR document to
  different formats without changing the IR or the walk.
