# Phase 6 Pre-Registration Protocol

## Status

PRE-REGISTERED — FROZEN PRIOR TO EXECUTION

Baseline: clean Review 1 `main` @ `8c2185d`. Review 1 documents remain frozen and historical.

This document is the locked Phase 6 contract recovered from the handover specification. It is committed **before** any 1,020-run sweep is executed. No Phase 6 CSV numbers have been inspected for this registration.

## Scope and exclusions

This protocol pre-registers a deterministic CPU-only C++17 simulation of selective sensor-frame offload.

- **In scope:** synthetic seeded traces, RAII payloads, three operating modes, bounded `std::multiset` queue, stateless `SafetyGuard`, serial `LocalProcessor`, 64 KiB chunked transport with a keyed `AttemptKey` oracle, mutually exclusive outcome accounting, and seed-level exact sign tests.
- **Out of scope:** CUDA, TensorRT, GPU timing, Jetson hardware, live sensors, and nuScenes/KITTI replay.

All numeric constants below are `REVIEW_1_PLACEHOLDER` simulation parameters, not calibrated vehicle measurements.

## Locked design controls

### 1. Operating modes

| Mode ID | Name | Selection and guard | Queueing and fallback |
|---|---|---|---|
| `fifo` | FIFO | Bypasses value-priority sorting. Frames enter the bounded queue in arrival order. | Arrival-order service. No `SafetyGuard`. No `LocalProcessor`. |
| `guarded` | Guarded | `EventSelector` computes \(S_i\), \(D_i = \max(\epsilon, d_i - t_{\text{now}})\), \(P_i = S_i / D_i\) with \(\epsilon = 1\,\text{ms}\). Stateless `SafetyGuard` uses \(T_{\text{tx}} + T_{\text{remote}} + N_{\text{chunks}} \cdot T_{\text{ret}} \le D_i\). | Highest \(P_i\) first; `arrival_seq` FIFO tie-break. Guard reject uses serial `LocalProcessor`. |
| `guarded-nofallback` | Guarded-NoFallback | Same scoring, queueing, and `SafetyGuard` as Guarded. | Guard reject is recorded as `N8`. Local fallback is disabled. |

All three modes consume the same ordered frame stream for a given `(scenario, seed)` and query the same keyed oracle `AttemptKey(seed, frame_id, chunk_index, attempt)`.

### 2. Seeds, horizon, and queue

- **Seeds:** integers `101` through `130` inclusive (\(K = 30\)).
- **Horizon:** \(T_H = 10.0\,\text{s}\). Frames are generated on \([0.0, 10.0)\).
- **Ingest delay:** configurable `ingest_delay_s` (default `0.0`).
- **Queue:** `std::multiset` with default capacity **64**, `evict_lowest()` when the queue is full and \(P_{\text{new}} > P_{\min}\) (`N6`); otherwise admission reject (`R`).
- **Transport:** chunk size \(\le 65{,}536\) bytes, ACK timeout \(100\,\text{ms}\), at most 3 attempts per chunk.
- **Packet loss placeholder:** \(0.5\%\), matching the Review 1 urban-cellular reference. Oracle outcomes depend only on `AttemptKey` and this loss rate.

### 3. Scoring and guard

\[
S_i = w_1 R_i + w_2 U_i + w_3 C_i - w_4 A_i
\]

Default weights: \(\{0.30, 0.25, 0.35, 0.10\}\). Non-positive scores are accepted.

\[
D_i = \max(\epsilon, d_i - t_{\text{now}}),\qquad \epsilon = 1\,\text{ms}
\]

If \(d_i - t_{\text{now}} \le 0\) at selection time, the frame is `N1` (`LateAtScheduling`) and does not enter the queue.

The guard is an optimistic success-path check. Invalid or missing estimates are unreachable. Retries and link backlog are outside the inequality.

## Frozen 1,020-run experiment matrix

Default cell unless a sweep overrides it: bandwidth \(8\,\text{Mbps}\) for the demo only. The confirmatory matrix does **not** introduce an `S0`/`gsp` dual-mode redesign.

| Experiment | Factors | Modes | Seeds | Runs |
|---|---|---|---:|---:|
| **E1** Bandwidth sweep | \(\{1, 2, 5, 10, 20, 50\}\) Mbps; queue capacity 64; deadline multiplier \(1.0\) | FIFO, Guarded, Guarded-NoFallback | 101–130 | \(6 \times 3 \times 30 = 540\) |
| **E2** Queue-capacity sensitivity | capacities \(\{8, 256\}\) at \(\{2, 10\}\) Mbps; deadline multiplier \(1.0\) | Guarded only | 101–130 | \(2 \times 2 \times 30 = 120\) |
| **E3** Deadline-multiplier sensitivity | multipliers \(\{0.5\times, 2.0\times\}\) at \(\{2, 10\}\) Mbps; queue capacity 64 | FIFO, Guarded, Guarded-NoFallback | 101–130 | \(2 \times 2 \times 3 \times 30 = 360\) |
| **Total** | | | | **1,020** |

CSV outputs, when later produced, live outside the repository in `../eval-output/`.

## Outcome taxonomy and accounting invariant

Every generated frame receives **exactly one** write-once outcome.

| Code | Locked name | Meaning |
|---|---|---|
| **C1** | On-time remote | Remote path finished on or before the deadline. |
| **C2** | On-time local | Local fallback finished on or before the deadline. |
| **N1** | `LateAtScheduling` | Deadline already passed at selection/ingest. |
| **N2** | `RemoteLate` | Remote path completed after the deadline. |
| **N3** | `OffloadFailed` | A chunk exhausted 3 ACK attempts. |
| **N4** | Local late (started) | Local processing started in time but finished after the deadline. |
| **N5** | Local late (busy) | Serial local processor was still busy at/after the deadline, so processing could not start in time. |
| **N6** | `EvictedFromQueue` | Resident frame displaced by a strictly higher-priority arrival. |
| **N7** | `PendingAtHorizon` | Still queued, in-flight, or executing when the 10 s horizon closes. |
| **N8** | `GuardRejectedNoFallback` | `SafetyGuard` rejected the frame in Guarded-NoFallback. |
| **R** | `AdmissionRejected` | Queue full and \(P_{\text{new}} \le P_{\min}\). Reported separately. |

`N4`/`N5` are the locked local-late pair. The table above is the implementation distinction used by `LocalProcessor`.

### Conservation invariant

Any run that violates this identity is invalid:

```text
C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8 + R == generated
```

`scripts/verify_accounting.py` checks the identity on exported CSVs.

### Path rules

1. `N1` is assigned at ingest/selection, before queue admission.
2. Queue admission: full and \(P_{\text{new}} > P_{\min}\) evicts the lowest resident as `N6`; otherwise the new frame is `R`.
3. At dispatch, Guarded/Guarded-NoFallback consult `SafetyGuard`. FIFO skips the guard and sends remotely.
4. Guard pass → `OffloadWorker` with keyed retries. Retry exhaustion → `N3`. Otherwise remote completion → `C1` or `N2`.
5. Guard fail in Guarded → `LocalProcessor` → `C2`, `N4`, or `N5`.
6. Guard fail in Guarded-NoFallback → `N8`.
7. Anything without a terminal outcome at \(t = 10.0\,\text{s}\) → `N7`.

## Metric definitions

### Primary metric: Deadline Compliance Rate (DCR)

```text
DCR = (C1 + C2) / (C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8)
```

`R` is excluded from the DCR denominator and reported separately.

### Robustness metric

```text
DCR_all = (C1 + C2) / generated
```

Always report the `R` count beside DCR and `DCR_all`. Deadline-miss rate alone is not a Phase 6 confirmatory metric.

## Pre-registered statistical rules

### Unit of inference

The statistical unit is the seed-level paired difference on seeds `101–130`. Frames inside one 10 s run are not treated as i.i.d.

Confirmatory pairs:

- Guarded − FIFO
- Guarded − Guarded-NoFallback

E1 contributes these pairs at each of 6 bandwidths. E3 contributes them at each of 4 `(multiplier, bandwidth)` cells. E2 is a Guarded-only sensitivity sweep and is descriptive unless a later amendment says otherwise.

### Two-sided exact sign test

Discard exact zero ties. Let \(n = n_+ + n_-\). The two-sided exact p-value is

\[
p = \min\!\left(1.0,\; 2 \sum_{j=0}^{\min(n_+, n_-)} \binom{n}{j} 0.5^{n}\right).
\]

### Bonferroni correction

Family-wise \(\alpha = 0.05\). The confirmatory family is the set of seed-paired Guarded−FIFO and Guarded−GuardNoFallback tests on E1 and E3:

\[
m = (6 \times 2) + (4 \times 2) = 20, \qquad \alpha_{\text{Bonf}} = 0.05 / 20 = 0.0025.
\]

### `n < 10` rule

If ties leave \(n < 10\), the cell is labelled `UNDETERMINED (n < 10)`. No reject / fail-to-reject claim is made. Descriptive statistics are still reported. Sign-test significance measures directional consistency, not practical effect size.

## Mandatory pre-run gate

These tests must pass under Release and ASan/UBSan `ctest` before the 1,020-run matrix is executed:

1. `test_outcome_precedence`
2. `test_horizon_boundary`
3. `test_cross_mode_identity`
4. `test_retry_exhaustion`
5. `test_accounting_invariant`

The experiment runner, when later used, must refuse a live sweep unless this protocol file is already committed.

## Deviation policy

Any post-registration change to modes, outcome names, queue default, matrix levels, seeds, horizon, oracle keying, or statistical rules must be logged below as a dated amendment and reported as exploratory, never confirmatory.

### Amendments

None at registration.
