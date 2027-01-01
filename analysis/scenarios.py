from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import pandas as pd
from scipy.stats import t

ROOT = Path(__file__).resolve().parents[1]
RUNNER = ROOT / "build" / "whatif_dashboard"
DEFAULTS = (20, 0, 1000, 1, 25)
DEFAULT_ANNUAL_BIRTH_PROBABILITY = 0.053


def simulate(population, months, seed, person, settings, households=False, progressive=False, payroll=False,
             healthcare=(0, 65, 0., 0.), archive=None, label="run", mortality=False,
             births=False, annual_birth_probability=DEFAULT_ANNUAL_BIRTH_PROBABILITY, childcare=False,
             independent_living=False, move_out_probability=.02, student_multiplier=.5, return_probability=.5,
             monthly_arrivals=0, emigration_probability=0., include_snapshot=False):
    tax, ubi, benefit, loss, retirement = settings
    params = (population, months, seed, person, tax / 100, ubi, benefit, loss / 100, retirement,
              int(households), int(progressive), int(payroll), *healthcare, int(mortality),
              int(births), annual_birth_probability, int(childcare), int(independent_living),
              move_out_probability, student_multiplier, return_probability, monthly_arrivals, emigration_probability)
    with TemporaryDirectory() as folder:
        result = subprocess.run([RUNNER, "--bundle"], input=" ".join(map(str, params)), text=True,
                                cwd=folder, capture_output=True, timeout=180)
        if result.returncode:
            raise RuntimeError(result.stderr or "Simulation failed")
        bundle = Path(folder) / "bundle"
        if archive is not None:
            for name in ("experiment.json", "statistics.csv", "people/statistics.csv"):
                archive.write(bundle / name, f"{label}-{seed}/{name}")
        frames = []
        for name in ("statistics.csv", "people/statistics.csv"):
            frame = pd.read_csv(bundle / name)
            frame["seed"] = seed
            frames.append(frame)
        if include_snapshot:
            snapshot = pd.read_csv(Path(folder) / "population_snapshot.csv")
            snapshot["seed"] = seed
            frames.append(snapshot)
            if archive is not None:
                archive.write(Path(folder) / "population_snapshot.csv", f"{label}-{seed}/population_snapshot.csv")
        return frames


def interval(frame, metric):
    """Pointwise 95% Student t interval for the mean across independent seeds."""
    group = frame.groupby("month")[metric]
    mean = group.mean()
    n = group.count()
    margin = group.sem() * t.ppf(0.975, n - 1)
    return mean, margin


def paired_interval(left, right, metric):
    """Mean and 95% t margin for within-seed differences at one month."""
    pairs = left[["seed", metric]].merge(right[["seed", metric]], on="seed",
                                        validate="one_to_one", suffixes=("_a", "_b"))
    differences = (pairs[metric + "_b"] - pairs[metric + "_a"]).dropna()
    n = len(differences)
    margin = differences.sem() * t.ppf(.975, n - 1) if n >= 2 else float("nan")
    return differences.mean(), margin


def saved():
    files = sorted((ROOT / "results").glob("*.csv"))
    legacy = ROOT / "statistics.csv"
    if legacy.exists():
        files.append(legacy)
    return files


def group_effects(baseline, alternative, threshold=100):
    """Summarize matched opening adults by initial employment status, equally weighting seeds."""
    columns = ["seed", "id", "opening_age", "opening_status", "resident", "net_worth"]
    pairs = baseline[columns].merge(alternative[columns], on=["seed", "id"],
                                    suffixes=("_base", "_alt"), validate="one_to_one")
    if len(pairs) != len(baseline) or len(pairs) != len(alternative):
        raise ValueError("Starting populations do not match")
    if not ((pairs.opening_age_base == pairs.opening_age_alt) &
            (pairs.opening_status_base == pairs.opening_status_alt)).all():
        raise ValueError("Starting characteristics differ across scenarios")
    groups = {"Employed": [0, 2], "Unemployed": [1], "Retired": [3]}
    rows = []
    for name, statuses in groups.items():
        group = pairs[(pairs.opening_age_base >= 18) & pairs.opening_status_base.isin(statuses)].copy()
        eligible = group[group.resident_base.astype(bool) & group.resident_alt.astype(bool)].copy()
        eligible["change"] = eligible.net_worth_alt - eligible.net_worth_base
        seed_rows = []
        for seed, sample in eligible.groupby("seed"):
            change = sample.change
            seed_rows.append({"seed": seed, "better": (change > threshold).mean(),
                              "worse": (change < -threshold).mean(),
                              "similar": (change.abs() <= threshold).mean(),
                              "change": change.mean()})
        per_seed = pd.DataFrame(seed_rows)
        row = {"group": name, "matched": len(eligible), "excluded": len(group) - len(eligible),
               "seeds": len(per_seed)}
        for metric in ("better", "worse", "similar", "change"):
            values = per_seed[metric] if not per_seed.empty else pd.Series(dtype=float)
            row[metric] = values.mean()
            row[metric + "_margin"] = (values.sem() * t.ppf(.975, len(values) - 1)
                                        if len(values) >= 2 else float("nan"))
        rows.append(row)
    return pd.DataFrame(rows)
