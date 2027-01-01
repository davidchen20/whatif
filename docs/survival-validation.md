# Age-specific survival validation

From the project root, run `.venv/bin/python analysis/survival_report.py` with the analysis dependencies installed. The command builds the Release cohort runner and prints the tables offline. Each cohort uses the production monthly simulation, seeds 1–100, and closed individual-mode populations. The age-specific runs select residents by exact opening age and pool survivor counts across seeds, weighting each opening resident equally.

## Acceptance criteria set before evaluation

- For 240 residents per seed facing 2% annual mortality over 50 years, the pooled count must fall inside the central 99.9% binomial range with survival probability 0.98 raised to the 50th power.
- For each ten-year cohort, the simulated proportion must be within two percentage points of its held-out benchmark. This is a project tolerance for absolute error across adjacent period tables. The 95% Wilson intervals describe Monte Carlo sampling uncertainty conditional on the opening count. They exclude uncertainty in the reference data.

The model uses 2023 mortality rates. The benchmark averages the male and female ratios of ending to opening life-table survivors from 2022, with equal weights at each starting age. These are synthetic period cohorts. They capture survival implied by a single year's rates. The averaging diagnostic uses only 2022 rates on both sides, isolating the effect of averaging annual risks before compounding. [SSA 2022 period life table, 2025 Trustees Report](https://www.ssa.gov/oact/STATS/table4c6_2022_TR2025.html)

## Results

| Cohort | Opening | Reference | Simulated | 95% Monte Carlo CI | Accepted range | Result |
|---|---:|---:|---:|---:|---:|---|
| 2% risk, 50 years | 24000 | 36.42% | 36.63% | 36.03%–37.24% | 35.40%–37.44% | PASS |
| Age 25 to 35 | 3008 | 98.40% | 98.47% | 97.97%–98.85% | 96.40%–100.00% | PASS |
| Age 50 to 60 | 3055 | 93.58% | 93.85% | 92.94%–94.64% | 91.58%–95.58% | PASS |
| Age 75 to 85 | 3118 | 58.67% | 61.77% | 60.05%–63.46% | 56.67%–60.67% | FAIL |

Effect of averaging annual 2022 death risks before compounding survival:

- Age 25: -0.0019 percentage points.

- Age 50: -0.0112 percentage points.

- Age 75: -0.1911 percentage points.
