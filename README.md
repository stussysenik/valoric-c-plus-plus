# valoric-c-plus-plus

C++20 kernel lowers one typed IR document into six framework targets.

**Reviewed 2026-11-27** · 2026-08-15 → 2026-08-20 · 13 commits

- **What it is** — Header-only algebra, evaluator, canonical JSON, and emitters under `include/valoric/`
- **Focus** — Keeps one document authoritative while the output framework changes
- **Learning outcome** — Generate, inspect, validate, diff, and emit IR from a terminal
- **Innovation** — Abstract `Target` walk breaks every emitter at compile time when a node kind is added
- **Build** — 5 days, 13 commits

## Screenshots / evidence

`valoric-shell registry`, built from HEAD on 2026-11-27 (excerpt):

```
registered targets:
  html     HTML5 output (design-token CSS, JS runtime)
  react    React/JSX output (use --target react)
  next     Next.js App Router project (use --target next)
  vue      Vue 3 SFC output (use --target vue)
```

## Run

```bash
cmake -S . -B build
cmake --build build
cd build && ctest --output-on-failure
./build/valoric-shell generate "counter" -o counter.html
./build/valoric-shell inspect "social feed app"
```

## Details

- Optional GUI: `cmake -S . -B build -DSlint_DIR=$HOME/slint-sdk/Slint-cpp-1.17.1-Darwin-arm64/lib/cmake/Slint`; 14 CTest suites cover NURBS, canonical JSON, and emit exhaustiveness
