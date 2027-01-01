"""Compare simulated birth and death rates with 2022 U.S. observations."""
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

import pandas as pd
from scipy.stats import t

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build-release"
SEEDS = range(1, 31)
POPULATION = 5000
MONTHS = 120
REFERENCES = {"birth_rate": (11.0, 8.0, 14.0), "death_rate": (9.841, 6.0, 14.0)}


def run(seed):
    # Dashboard study runner uses the same household and policy defaults as birth_study.py.
    settings = (POPULATION, MONTHS, seed, 0, .20, 0, 1000, .01, 25,
                1, 0, 0, 0, 65, 0, 0, 1, 1, .053)
    with TemporaryDirectory() as directory:
        subprocess.run([BUILD / "whatif_dashboard", "--study"], cwd=directory,
                       input=" ".join(map(str, settings)), text=True, check=True,
                       stdout=subprocess.DEVNULL)
        frame = pd.read_csv(Path(directory) / "statistics.csv")
    if len(frame) != MONTHS:
        raise ValueError(f"Expected {MONTHS} months for seed {seed}")
    opening = POPULATION
    years = []
    for year in range(10):
        rows = frame.iloc[year * 12:(year + 1) * 12]
        person_months = 0.0
        for row in rows.itertuples():
            closing = int(row.population)
            if closing != opening + int(row.births) - int(row.deaths):
                raise ValueError(f"Population balance failed for seed {seed}, month {row.month}")
            person_months += (opening + closing) / 2
            opening = closing
        exposure = person_months / 12
        years.append({"seed": seed, "year": year + 1,
                      "birth_rate": 1000 * rows.births.sum() / exposure,
                      "death_rate": 1000 * rows.deaths.sum() / exposure,
                      "population": opening})
    return years


def main():
    for args in (["cmake", "-S", ROOT, "-B", BUILD, "-DCMAKE_BUILD_TYPE=Release"],
                 ["cmake", "--build", BUILD, "--target", "whatif_dashboard", "-j4"]):
        subprocess.run(args, check=True, stdout=sys.stderr)
    data = pd.DataFrame([row for seed in SEEDS for row in run(seed)])
    print("| Year | Measure | 2022 U.S. | Simulation | 95% interval | Provisional range | Result |")
    print("|---:|---|---:|---:|---:|---:|---|")
    populations = []
    for year in (1, 5, 10):
        subset = data[data.year == year]
        for measure, (reference, low, high) in REFERENCES.items():
            values = subset[measure]
            mean = values.mean()
            margin = values.sem() * t.ppf(.975, len(values) - 1)
            result = ("Within range" if low <= mean <= high else "Outside range") if year == 1 else "Context"
            print(f"| {year} | {measure.replace('_', ' ').title()} | {reference:.2f} | {mean:.2f} | "
                  f"{mean - margin:.2f}–{mean + margin:.2f} | {low:.1f}–{high:.1f} | {result} |")
        population = subset.population
        populations.append(f"Year {year}: {population.mean():,.0f}")
    print(f"\nMean closing population (opening {POPULATION:,}): " + "; ".join(populations))


if __name__ == "__main__":
    main()
