# valoric-c-plus-plus

A faithful C++20 port of the Valoric generative design compiler kernel. Given a natural-language prompt, it produces a typed **Intermediate Representation (IR)** document, then emits that IR to **HTML, React, Vue 3, Svelte, Lit, or Next.js App Router** — one document, every target.

This is the kernel. The document model, the evaluator, the emitter, the design-token algebra — all of it, compiled to native code with zero runtime dependencies.

## What it is

Valoric transforms intent into running applications through a typed IR. You describe what you want; the factory generates what you described, deterministically, to every target.

```
"landing page with hero and pricing"
        │
        ▼
   ┌─────────┐
   │   IR    │  ← typed, deterministic, replayable
   └────┬────┘
        │
   ┌────┼────────────┬──────────┬──────────┐
   ▼    ▼            ▼          ▼          ▼
 HTML  React        Vue 3     Svelte     Lit
```

The IR is the single source of truth. Every target is a projection. Switching targets never changes the document.

## Architecture

| Layer | File | Role |
|-------|------|------|
| **IR core** | `include/valoric/ir.hpp` | Node, Cell, Val, Expr, Ty, eval/check/apply |
| **Design tokens** | `include/valoric/scale.hpp` | Closed color/type/radius/space ladder |
| **Generation** | `include/valoric/gen.hpp` | Prompt → IR (11 templates) |
| **Canonical** | `include/valoric/canonical.hpp` | Byte-stable JSON serialization |
| **Emit seam** | `include/valoric/emit.hpp` | Abstract Target + exhaustive walk |
| **Sections** | `include/valoric/sect.hpp` | Document section welding |
| **Geometry** | `include/valoric/geometry.hpp` | NURBS tessellation kernel |
| **Animation** | `include/valoric/anim.hpp` | Keyframe IR + sampling |
| **HTML target** | `include/valoric/targets/html.hpp` | HTML5 + CSS tokens + JS runtime |
| **React target** | `include/valoric/targets/react.hpp` | JSX + CSS-in-JS |
| **Vue target** | `include/valoric/targets/vue.hpp` | Vue 3 SFC |
| **Svelte target** | `include/valoric/targets/svelte.hpp` | `.svelte` component |
| **Lit target** | `include/valoric/targets/lit.hpp` | Web Component |
| **Next target** | `include/valoric/targets/next.hpp` | Next.js App Router project |
| **CLI shell** | `src/shell.cpp` | Command-line interface |
| **Slint GUI** | `src/shell_slint.cpp` + `ui/app.slint` | Desktop GUI (Slint) |
| **Tests** | `tests/*.cpp` | 14 test suites |

## Build

### Requirements

- C++20 compiler (Clang 15+, GCC 12+, or MSVC 2022+)
- CMake 4.0+
- (Optional) Slint SDK 1.17+ for the GUI target

### Configure + build

```bash
cmake -S . -B build
cmake --build build
```

### With GUI (Slint)

Point `Slint_DIR` to the SDK's CMake config:

```bash
cmake -S . -B build -DSlint_DIR=$HOME/slint-sdk/Slint-cpp-1.17.1-Darwin-arm64/lib/cmake/Slint
cmake --build build
```

### Run tests

```bash
cd build && ctest --output-on-failure
```

## Commands

### CLI — `valoric-shell`

```bash
# Generate from prompt → emit to target
./build/valoric-shell generate <prompt> [-o FILE] [--target html|react|vue|svelte|lit|next]

# Emit an existing IR document
./build/valoric-shell emit <doc.json> [-o FILE] [--target html|react|vue|svelte|lit|next]

# Inspect a prompt (IR summary)
./build/valoric-shell inspect <prompt>

# Create a blank document
./build/valoric-shell blank [-o FILE]

# Validate an IR document
./build/valoric-shell validate <doc.json>

# Diff two IR documents
./build/valoric-shell diff <a.json> <b.json>

# List registered targets and templates
./build/valoric-shell registry

# Kernel smoke demo
./build/valoric-shell demo
```

### GUI — `valoric-slint`

```bash
./build/valoric-slint
```

The GUI requires a display server. It renders the IR canvas, property panel, and template loader.

## Examples

```bash
# Generate a counter app as HTML
./build/valoric-shell generate "counter" -o counter.html

# Generate a landing page as React
./build/valoric-shell generate "landing page with hero and pricing" --target react -o App.jsx

# Generate a restaurant menu as Vue
./build/valoric-shell generate "restaurant" --target vue -o App.vue

# Generate a portfolio as Svelte
./build/valoric-shell generate "my portfolio" --target svelte -o App.svelte

# Inspect what a prompt produces
./build/valoric-shell inspect "social feed app"
```

## Templates

The generator classifies prompts into 11 templates:

| Prompt keywords | Template |
|-----------------|----------|
| counter | Counter (stateful incr/decrement) |
| todo, to-do | Todo list (input + each) |
| form, contact | Form (name + email + submit) |
| gallery, photo, image | Gallery (title + images) |
| dashboard, stats, metric | Dashboard (title + values) |
| landing, hero + pricing, features | Landing page (hero + grid + pricing) |
| restaurant, food menu, cafe | Restaurant (hero + menu grid) |
| portfolio, showcase | Portfolio (hero + project grid) |
| feed, social, timeline | Social feed (header + posts) |
| menu, catalog, product listing | Catalog (title + grid) |
| docs, documentation | Docs (nav + sidebar + article) |

## IR Algebra

```
10 color roles   → CrSurfaceDesk, CrTextPrimary, CrGrammar, CrGrammarSoft,
                    CrGolem, CrGolemSoft, CrAlive, CrAliveSoft, CrRefusal, CrRefusalSoft

13 type steps    → TsM2..Ts7, TsMonoM2..TsMono0 (font-size ladder)

4 radii          → RaS (4px), RaM (8px), RaL (16px), RaFull (9999px)

4 sections       → hero, feat, hours, foot
```

## Test suites

| Test | What it proves |
|------|----------------|
| `test_valoric` | Core IR evaluator and type checker |
| `test_geometry` | NURBS tessellation (lerp → bezier → NURBS) |
| `test_canonical` | Byte-stable JSON round-trip |
| `test_emit` | Target exhaustiveness (every NodeKind visited) |
| `test_html` | HTML output structure + token ladder |
| `test_react` | JSX output + CSS-in-JS |
| `test_gen` | Prompt classification + 11 templates |
| `test_anim` | Keyframe sampling determinism |
| `test_sect` | Section welding + collision detection |
| `test_vue` | Vue 3 SFC output |
| `test_svelte` | Svelte component output |
| `test_lit` | Lit web component output |
| `test_morph` | IR morphing/diff |
| `test_next` | Next.js App Router project structure |

## Design

- **Deterministic**: Same prompt → same IR → same output, every time, every target.
- **Local-first**: The IR is a pure value. No server, no runtime, no network.
- **Immutable data**: State is `fold(events)`. Every transform returns a new value.
- **Type-safe IR**: The evaluator is total over well-typed documents. Type mismatches are refusals, not panics.
- **Exhaustive emit**: Adding a new `NodeKind` variant breaks every target at compile time.

## License

This tree follows the Valoric factory law. See `CLAUDE.md` in the parent repository.
