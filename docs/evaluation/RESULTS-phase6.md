# Phase 6 Evaluation Results

## 1. Scope and boundary

CPU-only C++17 simulation. No GPU, CUDA, TensorRT, Jetson, or real-sensor claims.

This file is a skeleton. No measured values are filled in. The 1,020-run sweep has not been executed.

## 2. Methodology summary

- Horizon: 10.0 s, generation window [0.0, 10.0)
- Seeds: 101–130
- Modes: FIFO, Guarded, Guarded-NoFallback
- Queue default: 64, `std::multiset` with `evict_lowest()`
- Matrix: E1 `{1,2,5,10,20,50}` Mbps; E2 capacities `{8,256}` at `{2,10}` Mbps (Guarded); E3 deadline `{0.5×, 2.0×}` at `{2,10}` Mbps
- Invariant: `C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8 + R == generated`

## 3. DCR

```text
DCR = (C1 + C2) / (C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8)
DCR_all = (C1 + C2) / generated
```

`R` is reported separately.

| Scenario | Mode | Median DCR | IQR | R-rate | DCR_all |
|----------|------|------------|-----|--------|---------|
| E1 / placeholder | FIFO | -- | -- | -- | -- |
| E1 / placeholder | Guarded | -- | -- | -- | -- |
| E1 / placeholder | Guarded-NoFallback | -- | -- | -- | -- |

## 4. Outcome composition

| Scenario | Mode | generated | C1 | C2 | N1 | N2 | N3 | N4 | N5 | N6 | N7 | N8 | R | invariant |
|----------|------|-----------|----|----|----|----|----|----|----|----|----|----|----|-----------|
| placeholder | -- | -- | -- | -- | -- | -- | -- | -- | -- | -- | -- | -- | -- | -- |

## 5. Sign-test results

| Comparison | n | n+ | n- | n0 | p-value | Bonferroni? |
|------------|---|----|----|----|---------|-------------|
| Guarded vs FIFO | -- | -- | -- | -- | -- | -- |
| Guarded vs Guarded-NoFallback | -- | -- | -- | -- | -- | -- |

## 6. Notes

- No numbers are invented.
- Verify the invariant with `scripts/verify_accounting.py` before committing any later results.
- Do not run the 1,020-run sweep until `docs/evaluation/protocol-phase6.md` is committed.
