"""Compare matched baseline checks against external targets. See docs/baseline.md."""
from argparse import ArgumentParser
from pathlib import Path

import pandas as pd

from affordability import KEY, load, reconcile

CASES = {"baseline", "ages", "search", "payroll", "combined"}
LIFECYCLE = {"baseline", "ages", "ages_payroll", "lifecycle", "lifecycle_payroll"}
# BLS 2025 Table 3.3. The last age band is open-ended.
TARGETS = {(20, 24): .714, (25, 54): .836, (55, 64): .666, (65, 74): .267, (75, None): .085}


# Same BLS table, historical column excluded from parameter setting.
HISTORICAL = {"20-24": .707, "25-54": .809, "55-64": .639, "65-74": .265, "75+": .082}


def compare(root, lifecycle=False):
    a, h, runs = load(root, LIFECYCLE if lifecycle else CASES)
    reconcile(a, h, runs, all_first=True)
    a["participating"] = a.status.isin([0, 1, 2])
    a["retired"] = a.status.eq(3)
    bands = []
    for (low, high), target in TARGETS.items():
        group = a[a.age.between(low, high or float("inf"))]
        stats = group.groupby(KEY).participating.agg(["size", "mean"]).reset_index()
        stats["age"] = f"{low}-{high}" if high else f"{low}+"
        stats["target"] = target
        stats["gap_pp"] = (stats["mean"] - target) * 100
        if lifecycle:
            stats["historical_2015"] = stats.age.map(HISTORICAL)
            stats["historical_gap_pp"] = (stats["mean"] - stats.historical_2015) * 100
            stats = stats.join(group.groupby(KEY).retired.mean().rename("retired_share"), on=KEY)
        bands.append(stats)
    pension = a[a.age.between(70, 74) & (a.social_security > 0)].groupby(KEY).social_security
    older = a[a.age >= 67].copy()
    older["zero_net"] = older.net == 0
    older["receives"] = older.social_security > 0
    h["blocked"] = h.unfunded_10000 >= .01
    h["borrowing"] = h.loan >= .01
    h["no_net_with_debt"] = (h.net <= 0) & (h.debt >= .01)
    h["debt_over_year_net"] = (h.net > 0) & (h.debt > 12 * h.net)
    summary = h.groupby(KEY).agg(
        median_debt=("debt", "median"), borrowing=("borrowing", "mean"),
        blocked=("blocked", "mean"), avg_unfunded=("unfunded_10000", "mean"),
        no_net_with_debt=("no_net_with_debt", "mean"),
        debt_over_year_net=("debt_over_year_net", "mean"))
    summary = summary.join(older.groupby(KEY).agg(
        zero_net_67plus=("zero_net", "mean"), receives_67plus=("receives", "mean"),
        short_67plus=("after", "mean")))
    summary["pension_70_74"] = pension.mean()
    summary["beneficiaries_70_74"] = pension.size().reindex(summary.index, fill_value=0)
    return summary.join(runs.set_index(KEY)[["adult_shortfall_after_support_rate",
                                             "household_essentials_shortfall_rate"]]).reset_index(), pd.concat(bands)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--lifecycle", action="store_true")
    args = parser.parse_args()
    root = args.root
    summary, bands = compare(root, args.lifecycle)
    summary.to_csv(root / "checks.csv", index=False)
    bands.to_csv(root / "participation.csv", index=False)
    if args.lifecycle:
        final = bands[bands.month == 120].copy()
        final["mae_2025_pp"] = final.gap_pp.abs()
        final["mae_2015_pp"] = final.historical_gap_pp.abs()
        scores = final.groupby(["seed", "scenario"])[["mae_2025_pp", "mae_2015_pp"]].mean()
        scores.to_csv(root / "errors.csv")
        print(final.pivot_table(index="age", columns="scenario", values="mean").round(4).to_string())
        print(scores.groupby("scenario").mean().round(3))
    print(summary[summary.month == 120].groupby("scenario").mean(numeric_only=True).T.round(4).to_string())
