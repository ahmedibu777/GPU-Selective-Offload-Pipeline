#!/usr/bin/env python3
"""Skeleton for Phase 6 result plots.

Reads the external sweep CSV (produced off-repo, e.g. ../eval-output/) and
renders two figures:

  1. DCR comparison bar chart - FIFO vs Guarded vs Guarded-NoFallback.
  2. Outcome composition stacked bar - C1 / C2 / N1..N8 / R split by mode.

There is no real data yet. The column names below are PLACEHOLDERS and must be
confirmed against the external CSV schema before the first sweep is plotted.
No protocol or matrix values are hard-coded here.

Uses matplotlib + pandas (same stack as scripts/plot_metrics.py).
"""

import argparse
from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd

# ---------------------------------------------------------------------------
# Placeholder schema - confirm these against the external CSV header before
# running against real sweep output. Mode names match offload::OperatingMode.
# ---------------------------------------------------------------------------
MODE_COLUMN = "mode"
MODES = ["Fifo", "Guarded", "GuardedNoFallback"]
DCR_COLUMN = "dcr"
OUTCOME_COLUMNS = ["C1", "C2", "N1", "N2", "N3", "N4", "N5", "N6", "N7", "N8", "R"]

OUTPUT_DIR = Path("output/phase6")


def load_results(csv_path: Path) -> pd.DataFrame:
    """Load the sweep CSV and keep only the three locked modes.

    Raises ValueError with a clear message if required columns are absent, so
    the failure is obvious when the external schema changes.
    """
    frame = pd.read_csv(csv_path)

    required = [MODE_COLUMN, DCR_COLUMN] + OUTCOME_COLUMNS
    missing = [col for col in required if col not in frame.columns]
    if missing:
        raise ValueError(
            f"Missing required columns in {csv_path}: {sorted(missing)}"
        )

    # Normalize mode strings (strip whitespace) before filtering. The CSV may
    # use lowercase or hyphenated mode names; adjust this mapping to match it.
    frame[MODE_COLUMN] = frame[MODE_COLUMN].astype(str).str.strip()
    frame = frame[frame[MODE_COLUMN].isin(MODES)].copy()

    if frame.empty:
        raise ValueError(
            f"No rows for modes {MODES} in {csv_path}; "
            f"found: {sorted(frame[MODE_COLUMN].unique())}"
        )

    # Coerce numeric columns so aggregation does not silently concatenate.
    for col in [DCR_COLUMN] + OUTCOME_COLUMNS:
        frame[col] = pd.to_numeric(frame[col], errors="coerce")

    return frame


def plot_dcr_comparison(frame: pd.DataFrame, output: Path) -> None:
    """Bar chart of mean DCR by mode (FIFO vs Guarded vs Guarded-NoFallback)."""

    means = frame.groupby(MODE_COLUMN)[DCR_COLUMN].mean().reindex(MODES)

    fig, axis = plt.subplots(figsize=(7, 5))
    bars = axis.bar(means.index, means.values, color=["#1f77b4", "#2ca02c", "#d62728"])
    axis.set_ylabel("Mean DCR (compliant / non-R denominator)")
    axis.set_title("DCR comparison by operating mode")
    axis.set_ylim(0, 1)
    axis.grid(True, axis="y", alpha=0.3)
    axis.set_axisbelow(True)

    for bar in bars:
        height = bar.get_height()
        axis.annotate(
            f"{height:.3f}",
            xy=(bar.get_x() + bar.get_width() / 2, height),
            xytext=(0, 3),
            textcoords="offset points",
            ha="center",
            va="bottom",
            fontsize=9,
        )

    fig.tight_layout()
    output.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(output, dpi=300, transparent=True)
    plt.close(fig)
    print(f"Saved DCR comparison to {output}")


def plot_outcome_composition(frame: pd.DataFrame, output: Path) -> None:
    """Stacked bar of outcome counts by mode (R shown last, reported separately)."""

    sums = frame.groupby(MODE_COLUMN)[OUTCOME_COLUMNS].sum().reindex(MODES)

    fig, axis = plt.subplots(figsize=(8, 5))
    bottom = pd.Series([0.0] * len(sums), index=sums.index)
    colors = plt.cm.tab20.colors[: len(OUTCOME_COLUMNS)]

    for col, color in zip(OUTCOME_COLUMNS, colors):
        values = sums[col].astype(float)
        axis.bar(sums.index, values, bottom=bottom, label=col, color=color)
        bottom += values

    axis.set_ylabel("Frame count (summed over seeds)")
    axis.set_title("Outcome composition by operating mode")
    axis.legend(title="Outcome", ncol=2, fontsize=8, framealpha=0.9)
    axis.grid(True, axis="y", alpha=0.3)
    axis.set_axisbelow(True)

    fig.tight_layout()
    output.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(output, dpi=300, transparent=True)
    plt.close(fig)
    print(f"Saved outcome composition to {output}")


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Phase 6 result plots: DCR comparison and outcome composition."
    )
    parser.add_argument("csv", type=Path, help="Path to the external sweep results CSV")
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=OUTPUT_DIR,
        help="Directory to write the PNG figures into",
    )
    args = parser.parse_args()

    frame = load_results(args.csv)

    dcr_out = args.output_dir / "dcr_comparison.png"
    outcome_out = args.output_dir / "outcome_composition.png"

    plot_dcr_comparison(frame, dcr_out)
    plot_outcome_composition(frame, outcome_out)


if __name__ == "__main__":
    main()
