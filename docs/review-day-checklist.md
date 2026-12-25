# Review Day Checklist — 26 Dec 2026

**Goal:** everything that must be verified before the final Phase 6 submission.
One page. Tick each box only after the check is done. The sweep is running
elsewhere; this checklist governs the pre-submission gate, not the sweep itself.

## 1. Build & test gate

- [ ] `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` configures cleanly.
- [ ] `cmake --build build` compiles all targets with no warnings-as-errors.
- [ ] `ctest --test-dir build` passes: all 9 tests green (outcome_precedence,
    horizon_boundary, cross_mode_identity, retry_exhaustion, accounting_invariant
    plus the four pre-existing tests).
- [ ] Sanitized build (`OFFLOAD_ENABLE_SANITIZERS=ON`) passes `ctest` — required
    by the protocol pre-run gate before any 1,020-run sweep.

## 2. OutcomeAudit — missing-frame sentinel removed

- [ ] `OutcomeAudit::outcome_of()` returns `std::optional<OutcomeCode>` and
    returns `std::nullopt` for a frame with no recorded outcome.
- [ ] `N7PendingAtHorizon` is no longer returned by `outcome_of()` as a
    sentinel; it remains only as a real terminal outcome recorded by
    `OffloadPipeline` (horizon close / leftover queue).
- [ ] `test_horizon_boundary` updated: dereferences the optional and asserts
    `outcome_of(3)` / `outcome_of(4)` return `std::nullopt` (frames never
    generated). Test still passes.
- [ ] No other caller relies on the old `OutcomeCode` return type.

> Protocol / matrix values untouched: outcome names, queue default (64),
> horizon (10.0 s), seeds (101–130), matrix cell counts (540 / 120 / 360),
> and the accounting invariant are all unchanged.

## 3. Accounting verification (scripts/verify_accounting.py)

- [ ] Empty file → clean `FAIL: empty file or missing header`, exit non-zero
    (no crash/traceback).
- [ ] UTF-8 BOM file → BOM stripped, first header column recognized, verifies
    normally.
- [ ] Non-integer cell → clean per-row `FAIL` naming column + value, exit
    non-zero, no traceback.
- [ ] Missing required column → clean `FAIL: missing required columns`, exit
    non-zero.
- [ ] Invariant violation row → `FAIL` row line, exit non-zero.
- [ ] All-valid CSV → `ALL ROWS PASS`, exit zero.

## 4. Plotting skeleton (scripts/plot_phase6.py)

- [ ] `plot_phase6.py <csv>` loads the external CSV, validates required
    columns, and writes both PNGs without crashing.
- [ ] DCR comparison bar chart (FIFO vs Guarded vs Guarded-NoFallback) renders.
- [ ] Outcome composition stacked bar (C1/C2/N1..N8/R by mode) renders.
- [ ] Placeholder column names are clearly marked TODO and match the intended
    external CSV schema — to be confirmed when the first sweep output lands.

> No real data yet. Do not plot or report sweep numbers until the external CSV
> exists in `../eval-output/`.

## 5. Protocol & lock compliance

- [ ] `docs/evaluation/protocol-phase6.md` is committed and unchanged since
    pre-registration (no amendments after sweep start).
- [ ] No locked values edited: modes (FIFO / Guarded / GuardedNoFallback),
    outcome codes (C1, C2, N1–N8, R), matrix levels, seeds, horizon.
- [ ] `docs/evaluation/RESULTS-phase6.md` contains no measured values — it is
    a skeleton until the sweep completes.
- [ ] Deviation log is empty or every post-registration change is a dated
    amendment labelled exploratory.

## 6. External sweep output (running elsewhere)

- [ ] Sweep is the full 1,020-run matrix (E1: 540, E2: 120, E3: 360).
- [ ] CSV outputs land outside the repo in `../eval-output/` (not committed).
- [ ] Each run CSV passes `scripts/verify_accounting.py` (invariant per row).
- [ ] Seed-level paired differences computed for Guarded−FIFO and
    Guarded−GuardedNoFallback on E1 and E3 cells.

## 7. Statistical gate (confirmatory)

- [ ] Two-sided exact sign test applied per cell (ties discarded).
- [ ] Bonferroni-corrected alpha: `0.05 / 20 = 0.0025`.
- [ ] Cells with `n < 10` after ties labelled `UNDETERMINED (n < 10)`;
    no reject / fail-to-reject claim made for those cells.
- [ ] DCR reported with `R` count beside it; `DCR_all` reported as robustness
    metric; deadline-miss rate not used as a confirmatory metric.

## 8. Submission artifacts

- [ ] Repo contains only source, tests, docs, and scripts — no sweep CSVs or
    generated plots committed.
- [ ] `git status` shows only intended changes (this checklist, the three
    fix files, plus pre-existing Phase 6 reconciliation changes).
- [ ] README / docs still describe a CPU-only C++17 simulation; no CUDA,
    TensorRT, or Jetson claims added.

## Sign-off

Reviewer: ____________________   Date: 26 Dec 2026   All boxes ticked: ☐
