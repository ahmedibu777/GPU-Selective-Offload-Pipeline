# Documentation

## Review 1 documents (frozen)

The documents below describe the Review 1 CPU-first selective offload prototype
(baseline commit `8c2185d`). They are **frozen**: do not edit them to describe
Phase 6.

- [`adr-001.md`](adr-001.md) — CPU-first Review 1 scope (LOCKED)
- [`architecture.md`](architecture.md) — Review 1 CPU pipeline and scoring formula
- [`experiment-protocol.md`](experiment-protocol.md) — Review 1 experiment protocol (FROZEN FOR REVIEW 1)

## Phase 6 evaluation

Phase 6 work lives under [`docs/evaluation/`](evaluation/):

- [`evaluation/protocol-phase6.md`](evaluation/protocol-phase6.md) — Phase 6 pre-registration protocol. Locked modes are FIFO, Guarded, and Guarded-NoFallback. Commit this file before any 1,020-run sweep.
- [`evaluation/RESULTS-phase6.md`](evaluation/RESULTS-phase6.md) — Phase 6 results skeleton. No measured values yet.

## Scope reminder

This is a **CPU-only C++17 simulation**. Review 1 and the Phase 6 evaluation do
not collect GPU timing, do not use CUDA or TensorRT, and do not target Jetson
hardware. GPU acceleration is a separate Major Project extension and is not a
deliverable of this repository.
