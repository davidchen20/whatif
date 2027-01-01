"""Build the production simulation and print the P1.8 survival report."""
from io import StringIO
from pathlib import Path
import subprocess
import sys

import pandas as pd
from scipy.stats import binom, binomtest

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build-release"


def main():
    for args in (["cmake", "-S", ROOT, "-B", BUILD, "-DCMAKE_BUILD_TYPE=Release"],
                 ["cmake", "--build", BUILD, "--target", "survival_cohorts", "-j4"]):
        subprocess.run(args, check=True, stdout=sys.stderr)
    output = subprocess.check_output([BUILD / "survival_cohorts"], text=True)
    counts = pd.read_csv(StringIO(output)).groupby("age")[["opening", "survivors"]].sum()
    table = pd.read_csv(ROOT / "analysis/ssa2022_survival.csv").set_index("age")
    print("| Cohort | Opening | Reference | Simulated | 95% Monte Carlo CI | Accepted range | Result |")
    print("|---|---:|---:|---:|---:|---:|---|")
    for age, (opening, alive) in counts.iterrows():
        if age == -1:
            label = "2% risk, 50 years"
            target = .98 ** 50
            low, high = (count / opening for count in binom.interval(.999, opening, target))
        else:
            label = f"Age {age} to {age + 10}"
            lives = table[["male_lives", "female_lives"]]
            target = (lives.loc[age + 10] / lives.loc[age]).mean()
            low, high = max(0, target - .02), min(1, target + .02)
        rate = alive / opening
        ci = binomtest(alive, opening).proportion_ci(method="wilson")
        result = "PASS" if low <= rate <= high else "FAIL"
        print(f"| {label} | {opening} | {target:.2%} | {rate:.2%} | {ci.low:.2%}–{ci.high:.2%} "
              f"| {low:.2%}–{high:.2%} | {result} |")

    print("\nEffect of averaging annual 2022 death risks before compounding survival:")
    for age in (25, 50, 75):
        survival = 1 - table.loc[age:age + 9, ["male_q", "female_q"]]
        gap = survival.mean(axis=1).prod() - survival.prod().mean()
        print(f"\n- Age {age}: {100 * gap:+.4f} percentage points.")


if __name__ == "__main__":
    main()
