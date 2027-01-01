# Baseline checks after aligning ages

The engine now changes age at the opening of months 13, 25 and so on.
Statistics, person traces and billing use the same age. Birthdays are still
synchronized. A 17-year-old in month 12 receives adult expenses and UBI
eligibility in month 13. Across the five matched seeds the corrected
month-120 adult shortfall after support is **40.34%**, up from the previous
39.91% because the denominator no longer includes 497 children billed as minors.

## Participation and retirement

The original baseline gives everyone 16 or older a 61.8% initial participation
probability. An optional `PopulationConfig::participationByAge` map now sets
rates by inclusive lower age bound. Below the first bound the scalar still
applies. The age scenario uses [BLS Table 3.3, 2025](https://www.bls.gov/emp/tables/civilian-labor-force-participation-rate.htm)
for ages 16–19, 20–24, 25–34, 35–44, 45–54, 55–64, 65–74 and 75+.
The table below compares simulated labor force participation with the
initialization targets. This is an in-sample check and a drift diagnostic.
The targets describe a cross-section, not a forecast ten years ahead.

| Age | BLS | Default month 1 | Age rates month 1 | Age rates month 120 | Faster search only month 120 |
|---|---:|---:|---:|---:|---:|
| 20–24 | 71.4% | 60.8% | 70.6% | 28.5% | 66.4% |
| 25–54 | 83.6% | 61.6% | 83.4% | 68.4% | 82.3% |
| 55–64 | 66.6% | 62.1% | 66.7% | 72.3% | 83.1% |
| 65–74 | 26.7% | 61.2% | 27.1% | 63.1% | 82.5% |
| 75+ | 8.5% | 61.2% | 9.0% | 44.9% | 82.5% |

The search scenario uses the December 2024 BLS matched transitions from
outside the labor force to [unemployed](https://fred.stlouisfed.org/data/LNS17600000),
[employed](https://fred.stlouisfed.org/data/LNS17200000) and
[still outside](https://fred.stlouisfed.org/data/LNS18000000), in thousands.
The search proxy is 1,715 / (1,715 + 4,262 + 95,028) = 1.70% monthly, versus
0.5% by default. One month's aggregate flow cannot identify age-specific
probabilities. WhatIf also requires an unemployment step before hiring,
missing direct entry. Use age-specific entry, exit and retirement flows
before recommending a new default. The youngest group in month 120 was
below working age at initialization, so adjusting initial rates alone cannot help it.

## Affordability and debt

Five seeds (42–46), 10,000 people each, 120 months. Each row is a mean of
seed estimates at month 120. The combined case changes initial participation,
search and payroll together. All cases retain the same wages and housing settings.

| Case | Adults short after support | Short at 67+ | Household median debt | Homes borrowing | Homes exceeding test limit on new credit |
|---|---:|---:|---:|---:|---:|
| Corrected baseline | 40.34% | 36.04% | $21,726 | 43.3% | 39.5% |
| Age rates | 39.81% | 42.18% | $19,846 | 42.5% | 38.6% |
| Faster search | 23.21% | 21.60% | $1,223 | 22.2% | 18.5% |
| Payroll and Social Security | 31.69% | 2.34% | $8,443 | 35.4% | 31.9% |
| Combined | 18.63% | 1.63% | $0 | 18.5% | 15.1% |

The payroll case includes employee and employer taxes and estimated prior
earnings. Among recipients aged 70–74 the mean monthly benefit was $2,154,
compared with $2,106.71 for retired workers in [SSA Table 5.A1.1, December 2024](https://www.ssa.gov/policy/docs/statcomps/supplement/2025/5a.pdf).
The model uses 2026 dollars, so this is a rough magnitude check. All simulated
people 67+ received a payment at month 120 in the payroll case. Synthetic
work histories, automatic claiming and missing sources such as private
pensions make that apparent coverage an important limitation. In the default
case 37.5% at 67+ had zero net income.

The [Federal Reserve's 2024 household survey](https://www.federalreserve.gov/publications/2025-economic-well-being-of-us-households-in-2024-banking-and-credit.htm)
found roughly one-third of applicants were denied or received less than
requested. The engine always funds shortfalls. To measure exposure, the
diagnostic limits **new** credit to the unused portion of a hypothetical
$10,000 outstanding balance per personal or joint account, without calling in
existing loans. A household counts if at least one cent would go unfunded.
Under baseline conditions that averages $446 per home including zeros.
The survey measures annual applicants, so its rate cannot calibrate this
monthly stress test. No simulated transactions change. Modeling actual
rationing requires rules for unpaid bills, consumption cuts and lender losses.

At month 120, 18.1% of baseline homes held debt with nonpositive take-home
income. Another 22.3% held debt above 12 times positive monthly income.
These exposure measures cannot estimate defaults without repayment terms.

## Demographic scope

The fixed population reached age 109. Across the five baselines 784 people
were over 100 and 439 of those were employed. No children enter during the
decade. Introduce opt-in mortality and births before interpreting longer
runs. Preserve stable IDs, settle estates and joint liabilities, reassign
dependent support, and record newborns with guardians and costs. Test
opening population plus births minus deaths against closing population
and reconcile cash and debt through each transition. Keep a fixed cohort
mode for matched comparisons. Define denominator and attrition rules for
longitudinal hardship before mixing new entrants into the study.

## Reproduce

Use a fresh output root and the Python environment described in the README.

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target whatif_affordability whatif --parallel 4
root=results/experiments/baseline-run
for seed in 42 43 44 45 46; do
    ./build-release/whatif_affordability "$root/seed-$seed" "$seed" 10000 --baseline || break
done
.venv/bin/python analysis/baseline.py "$root"
./build-release/whatif --replay "$root/seed-42/experiment" "$root/check-42"
```

The script writes `checks.csv` and `participation.csv`. Fractions use 0–1
units and gaps use percentage points. Replay checks the monthly engine CSVs.
The study used GNU 13.3.0 on Linux x86_64 with source fingerprint
`c78b3b01c40576720a34b45e940f20057768db31ca60039d7bbd934bad59a5a2`.
