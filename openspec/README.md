# Openspec — Valoric C++

Spec-first development for the Valoric C++ kernel. Every change traces
through: `proposal.md` -> `specs/` -> implementation -> gate -> commit.

The Rust kernel at `~/Desktop/valoric-pure-rust/` is the proven reference.
Behavior parity against it is the primary gate.

## Semantic Release Goal: v0.1.0

The headless compiler — core IR, canonical serialization, pure evaluator,
scale algebra, emit seam, HTML + React targets, generation pipeline,
CLI shell, and test suite proving parity with the Rust reference.

See `changes/cpp-kernel/proposal.md` for the full scope.
