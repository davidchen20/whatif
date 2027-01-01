"""Summarize paired runs produced by whatif_affordability."""
import argparse
import json
from pathlib import Path

import pandas as pd

STATUS = {0: "employed", 1: "unemployed", 2: "self-employed", 3: "retired", 4: "outside"}
HOME = {0: "single", 1: "couple", 2: "family", 3: "roommates", 4: "multigenerational"}
SCENARIOS = {"baseline", "housing_low", "housing_high", "wages_low", "wages_high"}
KEY = ["seed", "scenario", "month"]


def load(root, scenarios=SCENARIOS):
    adults, homes, runs = [], [], []
    reference = None
    seeds = set()
    for folder in sorted(root.glob("seed-*")):
        bundle = folder / "experiment"
        doc = json.loads((bundle / "experiment.json").read_text())
        seed = doc["seed"]
        settings = (doc["build"], doc["population"], doc["months"], doc["scenarios"])
        if seed in seeds or (reference is not None and settings != reference):
            raise ValueError(f"Duplicate seed or incompatible experiments in {folder}")
        if set(doc["scenarios"]) != scenarios or doc["months"] != 120:
            raise ValueError(f"Unexpected study design in {folder}")
        reference = settings
        seeds.add(seed)
        adults.append(pd.read_csv(folder / "adults.csv").assign(seed=seed))
        homes.append(pd.read_csv(folder / "homes.csv").assign(seed=seed))
        for name in scenarios:
            runs.append(pd.read_csv(bundle / f"{name}.csv").assign(seed=seed, scenario=name))
    if not seeds:
        raise ValueError("No seed-* folders found")
    return tuple(pd.concat(frames, ignore_index=True) for frames in (adults, homes, runs))


def reconcile(adults, homes, runs, all_first=False):
    # Preserve strict comparisons for parity with the dashboard, including sub-cent gaps.
    expected = runs.set_index(KEY)
    expected = expected.loc[(all_first & (expected.index.get_level_values("month") == 1)) | (expected.index.get_level_values("month") == 120) |
                            ((expected.index.get_level_values("scenario") == "baseline") &
                             expected.index.get_level_values("month").isin([1, 2, 3, 12, 60]))]
    for frame, metric, reference in (
        (adults, "before", "adult_essentials_shortfall_rate"),
        (adults, "after", "adult_shortfall_after_support_rate"),
        (homes, "shortfall", "household_essentials_shortfall_rate"),
    ):
        actual = frame.groupby(KEY)[metric].mean()
        pd.testing.assert_series_equal(actual, expected[reference].sort_index(), check_names=False,
                                       atol=1e-12, rtol=0)
    for frame, identifier in ((adults, "id"), (homes, "home")):
        final = frame[frame.month == 120]
        counts = final.groupby(["seed", identifier]).scenario.nunique()
        if (counts != runs.scenario.nunique()).any() or frame.duplicated(KEY + [identifier]).any():
            raise ValueError("Missing or duplicated matched observations")


def adult_metrics(a):
    a = a.copy()
    a["helped"] = a.before > a.after
    a["pushed_below"] = a.after > a.before
    a["borrower"] = a.loan >= .01
    a["no_income"] = a.net == 0
    a["material_gap"] = a.gap >= .01
    a["gap_if_short"] = a.gap.where(a.material_gap)
    a["job"] = a.status.map(STATUS)
    a["living"] = a.standard.map({0: "low", 1: "middle", 2: "high"})
    a["age_group"] = pd.cut(a.age, [17, 24, 34, 44, 54, 64, float("inf")],
                            labels=["18-24", "25-34", "35-44", "45-54", "55-64", "65+"])
    # Stable ID order breaks ties for equal-count income bins.
    ranks = a.sort_values("id").groupby(KEY).net.rank(method="first", pct=True)
    a["decile"] = pd.cut(ranks, [i / 10 for i in range(11)], labels=False) + 1
    return a


def by_group(frame, dimensions, metrics):
    parts = []
    for dim in dimensions:
        grouped = frame.groupby(KEY + [dim], observed=True)
        part = grouped.agg(**metrics).reset_index().rename(columns={dim: "group"})
        part["dimension"] = dim
        parts.append(part)
    return pd.concat(parts, ignore_index=True)


def summarize(adults, homes, runs):
    reconcile(adults, homes, runs)
    a = adult_metrics(adults)
    h = homes.copy()
    h["composition"] = h.type.map(HOME)
    h["earner_group"] = h.earners.clip(upper=2).map({0: "none", 1: "one", 2: "two-plus"})
    h["one_adult_with_children"] = (h.adults == 1) & (h.children > 0)
    h["borrower"] = h.loan >= .01
    shared = dict(median_net=("net", "median"), median_essentials=("essentials", "median"),
                  median_savings=("savings", "median"), median_debt=("debt", "median"),
                  borrower_rate=("borrower", "mean"), mean_loan=("loan", "mean"))
    personal = dict(**shared, people=("id", "size"), before=("before", "mean"), after=("after", "mean"),
                    short_count=("before", "sum"), mean_gap_if_short=("gap_if_short", "mean"),
                    no_income=("no_income", "mean"), helped=("helped", "mean"),
                    pushed_below=("pushed_below", "mean"))
    household = dict(**shared, homes=("home", "size"), pooled=("shortfall", "mean"),
                     mean_joint_loan=("joint_loan", "mean"))
    summary = a.groupby(KEY).agg(**personal).join(
        h.groupby(KEY).agg(**household).add_prefix("home_")).reset_index()
    baseline = summary[summary.scenario == "baseline"].set_index(["seed", "month"])
    for column in ("before", "after", "home_pooled", "borrower_rate", "home_borrower_rate"):
        summary[column + "_delta_pp"] = 100 * (summary[column] -
            summary.set_index(["seed", "month"]).index.map(baseline[column]))
    components = ["housing", "utilities", "food", "transport", "healthcare", "tuition", "unexpected"]
    for name in components:
        personal["mean_" + name] = (name, "mean")

    # Equal exposure to the full ten years. Keep ongoing and completed spells separate.
    cohort = a[(a.month == 120) & (a.adult_months == 120)].copy()
    cohort["ever"] = cohort.short_months > 0
    cohort["temporary_only"] = cohort.ever & (cohort.longest_spell < 12)
    cohort["persistent"] = cohort.longest_spell >= 12
    cohort["ongoing_year"] = cohort.current_spell >= 12
    cohort["depleted"] = cohort.depletions > 0
    cohort["borrowed"] = cohort.borrowing_months > 0
    cohort["recovered"] = cohort.recoveries > 0
    cohort["all_adults"] = "all"
    cohort["duration"] = "none"
    cohort.loc[cohort.temporary_only, "duration"] = "under_12"
    cohort.loc[cohort.persistent, "duration"] = "12_plus"
    spells = dict(people=("id", "size"), mean_months=("short_months", "mean"),
                  mean_longest=("longest_spell", "mean"), mean_gap_total=("total_gap", "mean"),
                  mean_borrowed=("total_borrowed", "mean"))
    for field in ("ever", "temporary_only", "persistent", "ongoing_year", "depleted", "borrowed", "recovered"):
        spells[field] = (field, "mean")
    return {
        "snapshots": summary,
        "adult_groups": by_group(a, ["job", "living", "age_group", "student", "decile"], personal),
        "household_groups": by_group(h, ["composition", "earner_group", "one_adult_with_children"], household),
        "duration": by_group(cohort, ["all_adults", "duration", "job"], spells),
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    for name, table in summarize(*load(root)).items():
        table.to_csv(root / f"{name}.csv", index=False)
