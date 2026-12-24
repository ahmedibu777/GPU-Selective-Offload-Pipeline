# Phase 6 Results

## 1. Scope & Boundary

CPU-only C++17 simulation. No GPU, CUDA, TensorRT, Jetson, or real-sensor claims.

## 2. Methodology Summary

- Horizon: 10.0 s, generation window [0.0, 10.0)
- Seeds: 101–130
- Modes: fifo, gsp
- Invariant: C1 + C2 + N1 + N2 + N3 + N4 + N5 + N6 + N7 + N8 + R == generated

## 3. DCR Table

DCR = (C1 + C2) / generated

| Scenario | Mode | Median DCR | IQR | ... |
|----------|------|------------|-----|-----|
| S0 | fifo | -- | -- | |
| S0 | gsp | -- | -- | |

## 4. Outcome Composition

| Scenario | Mode | generated | C1 | C2 | N1 | ... | R | invariant |
|----------|------|-----------|----|----|----|-----|---|-----------|
| ... | ... | -- | -- | -- | -- | ... | -- | -- |

## 5. Sign-Test Results

| Scenario | n | n+ | n- | n0 | p-value | Significant (Bonferroni)? |
|----------|---|----|----|----|---------|---------------------------|
| S0 | -- | -- | -- | -- | -- | -- |

## 6. Notes

No numbers invented. Verify invariant with `scripts/verify_accounting.py` before committing results.
