# Age-dependent work and retirement

How much of the ten-year drift persists when employment transitions depend
on age? The mean absolute participation gap at month 120 fell from 27.30
percentage points with age-specific starting rates alone to 3.69 points
with age-dependent monthly transitions. The largest remaining gap is at
65–74. Keep the transition model experimental.

| Age | BLS 2025 | Starting rates only | Starting rates and transitions |
|---|---:|---:|---:|
| 20–24 | 71.4% | 28.5% | 68.4% |
| 25–54 | 83.6% | 68.4% | 82.4% |
| 55–64 | 66.6% | 72.3% | 61.5% |
| 65–74 | 26.7% | 63.1% | 20.6% |
| 75+ | 8.5% | 44.9% | 5.6% |

The study used 10,000 people per seed, seeds 42–46, and five household
scenarios. The table averages participation within each age group across
seeds. Errors average absolute gaps equally across groups and seeds.
[BLS Table 3.3](https://www.bls.gov/emp/tables/civilian-labor-force-participation-rate.htm)
supplies both the 2025 calibration targets and a separate 2015 column.
Against the 2015 values the errors were 27.26 and 3.04 points respectively.
That historical comparison tests sensitivity to another reference year.
It cannot validate individual transitions or predict future labor markets.

## Rules and assumptions

The optional `EmploymentConfig::transitionsByAge` map uses inclusive lower
age bounds. An empty map or an age below the first key preserves existing
behavior. Initial participation remains a separate population setting.
The following values illustrate the field order.

```cpp
scenario.employment.transitionsByAge[65] = {
    .directHire = .01, .startSearch = .005, .leave = .04, .retire = .01
};
```

- Someone outside the labor force can enter a job directly or start searching.
  These outcomes share a single uniform draw and their probabilities must sum
  to at most one. Direct hires receive regular wage and part-time draws.
- The existing savings retirement rule runs first. Among remaining workers
  and job seekers an age-dependent retirement draw precedes a temporary exit
  draw. Retirement is permanent and clears wages. Temporary exit allows later
  re-entry. Only people who have not changed status face ordinary hiring or
  layoff decisions. Benefit eligibility remains separate from employment.
- The study uses target participation p and a hypothetical monthly turnover
  parameter t of 0.12 below 25 and 0.06 otherwise. Entry is p × t and exit
  is (1 − p) × t. At fixed age without retirement this gives a stationary
  active share p. The direct hire share of entry is 4,262 / (4,262 + 1,715),
  from December 2024 BLS flows into [employment](https://fred.stlouisfed.org/data/LNS17200000)
  and [unemployment](https://fred.stlouisfed.org/data/LNS17600000).
- Monthly retirement probabilities are assumed to be 0 before 55, 0.2%
  at 55–64, 1% at 65–74 and 2.5% thereafter. Participation targets alone
  cannot identify turnover, retirement or the age-specific mix of entrants.

## Household consequences

| Scenario | Adults short after support | Short at 67+ | Median household debt |
|---|---:|---:|---:|
| Default | 40.34% | 36.04% | $21,726 |
| Age-specific starts | 39.81% | 42.18% | $19,846 |
| Age-specific starts and transitions | 44.12% | 73.06% | $16,318 |
| Age-specific starts with payroll | 29.34% | 2.86% | $1,882 |
| Age-specific starts and transitions with payroll | 24.57% | 3.67% | $0 |

Payroll includes taxes and Social Security. With it disabled, 89.75% of
people aged 67+ had zero net income under age-dependent transitions. With
it enabled, all people 67+ received benefits at month 120. Both outcomes
require scrutiny of prior earnings, claiming and private retirement income.
A zero median debt still coexisted with 18% of homes borrowing that month.
The study keeps population membership fixed and excludes deaths and births.

## Reproduce

Use a fresh directory with the Python environment from the README.

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target whatif_affordability whatif --parallel 4
root=results/experiments/lifecycle-run
for seed in 42 43 44 45 46; do
    ./build-release/whatif_affordability "$root/seed-$seed" "$seed" 10000 --lifecycle || break
done
.venv/bin/python analysis/baseline.py "$root" --lifecycle
./build-release/whatif --replay "$root/seed-42/experiment" "$root/check-42"
```

The report writes checks.csv, participation.csv and errors.csv. Source
fingerprint c66b478d2c2c9dde6cf708047338e61b77c7855f9e2868ba38fb5aacba342c85,
GNU 13.3.0, Linux x86_64.
