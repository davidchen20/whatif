"""Reproduce the matched household study in docs/births.md using Python's standard library."""

import argparse
import csv
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

RUNNER = Path(__file__).resolve().parents[1] / "build-release" / "whatif_dashboard"
POPULATION, MONTHS, SEED = 10_000, 120, 42
CASES = (("Fixed", False, False), ("Mortality", True, False),
         ("Births", False, True), ("Both", True, True))


def run(runner, mortality, births):
    # Same household, tax, employment and healthcare settings in every case.
    settings = (POPULATION, MONTHS, SEED, 0, 0.20, 0, 1000, 0.01, 25,
                1, 0, 0, 0, 65, 0, 0, int(mortality), int(births), 0.053)
    with TemporaryDirectory() as directory:
        subprocess.run([runner, "--study"], cwd=directory, text=True, check=True,
                       input=" ".join(map(str, settings)))
        with (Path(directory) / "statistics.csv").open(newline="") as source:
            rows = list(csv.DictReader(source))
    if len(rows) != MONTHS:
        raise ValueError(f"Expected {MONTHS} monthly observations, got {len(rows)}")
    population = POPULATION
    for month, row in enumerate(rows, 1):
        population += int(row["births"])
        population -= int(row["deaths"])
        if int(row["month"]) != month or int(row["population"]) != population:
            raise ValueError(f"Population mismatch at month {month}")
    return rows


def report(runner):
    print("| Case | Year | Living | Born during run, alive | Under 18 | Births | Deaths | "
          "Consumption ($M) | Shortfall | New loans ($M) |")
    print("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    for name, mortality, births in CASES:
        rows = run(runner, mortality, births)
        for end in range(12, MONTHS + 1, 12):
            year = rows[end - 12:end]
            last = year[-1]
            born = sum(int(row["births"]) for row in year)
            deaths = sum(int(row["deaths"]) for row in year)
            purchases = sum(float(row["total_consumption"]) for row in year)
            shortfall = sum(float(row["household_essentials_shortfall_rate"]) for row in year) / 12
            loans = sum(float(row["new_borrowing"]) for row in year)
            print(f"| {name} | {end // 12} | {last['population']} | {last['living_newborn_cohort']} | "
                  f"{last['children']} | {born} | {deaths} | {purchases / 1e6:.2f} | "
                  f"{shortfall:.2%} | {loans / 1e6:.2f} |")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runner", type=Path, default=RUNNER)
    report(parser.parse_args().runner.resolve())
