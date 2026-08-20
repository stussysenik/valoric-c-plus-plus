# Openspec — Valoric C++

Spec-first development for the Valoric C++ kernel. Every change traces
through: `proposal.md` -> `specs/` -> implementation -> gate -> commit.

The Rust kernel at `~/Desktop/valoric-pure-rust/` is the proven reference.
Behavior parity against it is the primary gate.

## Semantic Release Goal: v0.1.0 — The Headless Compiler

Status: **IMPLEMENTED** — v0.1.0 headless compiler complete (HTML + React targets, CLI wired)

### What's shipped

| Module | File | Tests | Status |
|--------|------|-------|--------|
| Core IR + evaluator | `include/valoric/ir.hpp` | `test_valoric` | ✅ |
| Design-token algebra | `include/valoric/scale.hpp` | (covered by ir.hpp) | ✅ |
| Geometry kernel (NURBS) | `include/valoric/geometry.hpp` | `test_geometry` | ✅ |
| Canonical serialization | `include/valoric/canonical.hpp` | `test_canonical` | ✅ |
| Emit seam + walk | `include/valoric/emit.hpp` | `test_emit` | ✅ |
| HTML target | `include/valoric/targets/html.hpp` | `test_html` | ✅ |
| Gen pipeline | `include/valoric/gen.hpp` | `test_gen` | ✅ |
| CLI shell | `src/shell.cpp` | (manual) | ✅ |
| Slint GUI | `ui/app.slint` + `src/shell_slint.cpp` | (needs display) | ✅ |
| React target | `include/valoric/targets/react.hpp` | `test_react` | ✅ |

### Success criteria (from proposal.md)

- ✅ `cmake --build .` exits 0 on a clean tree
- ✅ `./valoric-shell generate "a counter app" -o out.html` produces valid HTML
- ✅ `./valoric-shell emit doc.json -o out.html` round-trips IR through JSON
- ✅ `./valoric-shell registry` lists the `html` target
- ✅ `./test_valoric` exits 0 — every test suite passes
- ✅ React target — wired into CLI via `--target react`

See `changes/cpp-kernel/proposal.md` for the full scope.
