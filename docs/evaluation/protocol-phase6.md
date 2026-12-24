# Phase 6 Pre-Registration Protocol

## Status

PRE-REGISTERED — FROZEN PRIOR TO EXECUTION  
Baseline commit: `8effe84` (CPU-only C++17; Review 1 documents remain frozen and historical).

## Scope and Exclusions

This protocol pre-registers the deterministic CPU-only evaluation of **Guarded Selective Priority (GSP)** versus **FIFO** offload under controlled synthetic simulation.

- **In scope:** C++17 simulation, stateless `SafetyGuard`, serial `LocalProcessor` fallback, deterministic keyed channel oracle (`AttemptKey`), MECE outcome accounting, and exact non-parametric statistical inference across paired seeds.
- **Out of scope:** CUDA kernels, TensorRT engines, GPU timing, Jetson hardware claims, and real-sensor latency measurements. No physical-hardware throughput claims are made.

## Locked Design Controls

### 1. Operating Modes (Dual-Mode Comparison)

| Mode ID | Policy | Selection & Safety Guard | Queueing & Fallback |
|---|---|---|---|
| `fifo` | FIFO Baseline | No value filtering; no `SafetyGuard` | Arrival-order bounded queue |
| `gsp` | Guarded Selective Priority | Value scoring + stateless `SafetyGuard` ($T_{\text{tx}} + T_{\text{remote}} + N_{\text{chunks}} \cdot T_{\text{ret}} \le D_i$) | Priority queue by $P_i = S_i / D_i$; serial `LocalProcessor` fallback where configured |

### 2. Seeds and Simulation Horizon

- **Seeds:** Integer seeds `101` through `130` inclusive (**$K = 30$ independent seeds**).
- **Generation window:** Half-open interval $[0.0,\; 10.0)$ s. Frames with `arrival_time_s >= 10.0` are **not** generated and are excluded from `generated`.
- **Horizon close ($T_H$):** **`10.0 s`** exact. Terminal events occurring at $t \le 10.0\text{ s}$ (closed right boundary) are recorded normally; frames without a terminal event at $t \le 10.0\text{ s}$ are censored as `R` (`ResidualInHorizon`).
- **Cross-mode frame identity:** For each `(scenario, seed)`, both modes MUST consume the exact same ordered frame stream (`frame_id`, `timestamp_s`, `data_size_bytes`, `deadline_s`, and scoring attributes) and the exact same stateless `AttemptKey(seed, frame_id, chunk_index, attempt)` channel oracle.

## Frozen 1,020-Run Experiment Matrix

The matrix uses three one-factor-at-a-time (OFAT) sweeps around a single shared nominal anchor **`S0`**, deduplicated so `S0` is executed once per `(mode, seed)`:

- **Shared Nominal Anchor `S0`:** `bandwidth_mbps = 8.0` (matching Review 1's urban-cellular reference rate), `queue_capacity = 32` frames, `deadline_multiplier = 1.00`.

| Experiment | Swept Factor | Levels (nominal marked `*`) | Total Levels | Unique Beyond `S0` |
|---|---|---|---:|---:|
| **E1** | Link bandwidth (Mbps) | `2, 4, 6, 8*, 12, 16, 24` | 7 | 6 |
| **E2** | Queue capacity (frames) | `4, 8, 16, 32*, 64, 128` | 6 | 5 |
| **E3** | Deadline multiplier | `0.50, 0.75, 1.00*, 1.25, 1.50, 2.00` | 6 | 5 |

*(Exact level values above are frozen upon commit of this document; confirm before launching runs.)*

### Run-Count Arithmetic

| Quantity | Formula | Count |
|---|---|---:|
| Unique scenarios | `1 (S0) + 6 (E1) + 5 (E2) + 5 (E3)` | **17** |
| Operating modes | `{fifo, gsp}` | **2** |
| Configurations | `17 \times 2` | **34** |
| Seeds per configuration | `101..130` | **30** |
| **Total unique runs** | **`17 \times 2 \times 30`** | **1,020** |
| Paired seed differences (`gsp − fifo`) | `17 \times 30` | **510** |

## Outcome Taxonomy and Accounting Invariant

Every frame generated in $[0.0, 10.0)$ s receives **exactly one** write-once terminal outcome:

| Code | Name | Description |
|---|---|---|
| **C1** | `CompletedRemoteOnTime` | All chunks ACKed, `completion_time_s <= deadline_s`, and `completion_time_s <= 10.0` |
| **C2** | `CompletedLocalOnTime` | Local fallback completed, `completion_time_s <= deadline_s`, and `completion_time_s <= 10.0` |
| **N1** | `GuardRejectedNoFallback` | Rejected by `SafetyGuard` and not admitted to local fallback |
| **N2** | `QueueAdmissionDrop` | Rejected upon arrival to a full offload queue (not evicted) |
| **N3** | `RetryExhausted` | Chunk exhausted `max_attempts` with `t_exhaust <= deadline_s` and `t_exhaust <= 10.0` |
| **N4** | `DeadlineMissRemote` | Remote path missed deadline (`t > deadline_s`) or expired inside horizon (`deadline_s <= 10.0`) |
| **N5** | `DeadlineMissLocal` | Local path missed deadline (`t > deadline_s`) or expired inside horizon (`deadline_s <= 10.0`) |
| **N6** | `QueueEvicted` | Admitted to offload queue, later displaced by higher-priority arrival before dispatch |
| **N7** | `LocalQueueDropOrReject` | Routed to local fallback but dropped/rejected (full serial queue or invalid input) |
| **N8** | `SelectorFilteredOut` | Filtered out by `EventSelector` prior to `SafetyGuard` and queueing |
| **R** | `ResidualInHorizon` | Still queued, in-flight, or executing at `10.0 s` with no terminal event at `t <= 10.0` |

### Exact Conservation Invariant (Hard Fail)

Any run violating the identity below is **invalid** and aborts aggregation:

```text
C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8 + R == generated
```

### Outcome Precedence (Highest to Lowest)

1. `N8` (`SelectorFilteredOut`)
2. `N1` (`GuardRejectedNoFallback`) — skipped when routed to local fallback
3. `N2` (`QueueAdmissionDrop`) / `N6` (`QueueEvicted`) — skipped if routed to local fallback
4. `N7` (`LocalQueueDropOrReject`)
5. Terminal execution outcome at $t \le 10.0\text{ s}$:
   - Retry exhaustion vs. deadline miss: `t_exhaust <= deadline_s` yields **`N3`** (exact tie counts as `N3`); `t_exhaust > deadline_s` yields **`N4`** (provided `deadline_s <= 10.0`).
   - Late completion (`completion_time_s > deadline_s`, `<= 10.0`) yields **`N4`** (remote) or **`N5`** (local).
   - On-time completion (`completion_time_s <= deadline_s`, `<= 10.0`) yields **`C1`** (remote) or **`C2`** (local).
   - Incomplete/in-flight at `10.0 s` with `deadline_s <= 10.0` yields **`N4`** or **`N5`**.
6. `R` (`ResidualInHorizon`) — no terminal event occurred at $t \le 10.0\text{ s}$.

## Metric Definitions

### Primary Confirmatory Metric: Deadline Completion Rate (DCR)

```text
DCR = (C1 + C2) / generated
```

`R` is deliberately retained in the denominator so that stalling frames past the 10.0 s horizon cannot artificially inflate completion rate, and so both modes share the identical denominator `generated` for every `(scenario, seed)`.

### Secondary Diagnostic (Sensitivity Only)

```text
DCR_resolved = (C1 + C2) / (generated - R)     [NA if generated == R]
```

Also log per run (non-confirmatory diagnostics): individual `C1..R` counts, `in_flight_chunks`, `in_flight_bytes`, transmitted bytes, chunk retries, and `eviction_count` vs. `admission_drop_count`.

## Pre-Registered Statistical Rules

### 1. Unit of Inference: Seed-Level Paired Differences

Frames within a single 10 s run share queue state and link serialization and are **not** i.i.d. All hypothesis tests operate exclusively on seed-level paired differences within each scenario $s \in \{1, \dots, 17\}$:

$$\Delta_{s,k} = \text{DCR}_{\text{gsp}}(s, k) - \text{DCR}_{\text{fifo}}(s, k), \qquad k \in \{101, \dots, 130\}.$$

### 2. Two-Sided Exact Sign Test

Following Dixon & Mood (1946):

- Discard exact zero ties: $n_+ = |\{k : \Delta_{s,k} > 0\}|$, $n_- = |\{k : \Delta_{s,k} < 0\}|$, $n_0 = |\{k : \Delta_{s,k} = 0\}|$, effective sample size $n = n_+ + n_- = 30 - n_0$.
- Exact two-sided p-value under $H_0: P(\Delta > 0) = P(\Delta < 0) = 0.5$:

$$p_s = \min\!\left(1.0,\; 2 \sum_{j=0}^{\min(n_+, n_-)} \binom{n}{j} 0.5^{n}\right).$$

### 3. Multiple-Comparison Correction (Bonferroni)

Following Dunn (1961), family-wise error rate is controlled at $\alpha_{\text{FWER}} = 0.05$ across the full confirmatory family of **$m = 17$ unique scenarios** (counting `S0` once):

$$\alpha_{\text{Bonf}} = \frac{0.05}{17} \approx 0.002941.$$

Per-sweep families (E1: $m=7$, E2: $m=6$, E3: $m=6$) may be reported only as clearly labeled secondary sensitivity checks.

### 4. Exact `n < 10` Rule (Tie-Depleted Cells)

If exact ties reduce the effective non-tied seed count to **`n < 10`**, the cell is labeled:

```text
INCONCLUSIVE — UNDERPOWERED (n < 10)
```

No reject/fail-to-reject claim is made for that cell. **Mathematical justification:** under a two-sided exact sign test at $\alpha_{\text{Bonf}} = 0.05/17 \approx 0.002941$, even a unanimous split cannot reject for $n \le 9$:

- $n = 9$ unanimous ($9/0$): $p = 2 \cdot 0.5^9 = 1/256 \approx 0.003906 > 0.002941$ (cannot reject).
- $n = 10$ unanimous ($10/0$): $p = 2 \cdot 0.5^{10} = 1/512 \approx 0.001953 < 0.002941$ (first rejectable $n$).

Descriptive statistics (median $\Delta$, IQR, $n_+$, $n_-$, $n_0$) MUST still be reported for every cell, including `n < 10` cells and null/adverse outcomes.

## Mandatory Pre-Run Gate

All 5 boundary/accounting tests MUST pass under both Release and ASan/UBSan (`ctest`) before executing the 1,020-run matrix:

1. `test_outcome_precedence`
2. `test_horizon_boundary`
3. `test_cross_mode_identity`
4. `test_retry_exhaustion`
5. `test_accounting_invariant`

## Deviation Policy

Any post-registration change to parameters, outcomes, seeds, horizon, or statistical rules MUST be logged as a dated amendment below and reported as **exploratory**, never confirmatory.
