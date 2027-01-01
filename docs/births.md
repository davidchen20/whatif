# Births and fertility

Births default to off and require household mode. In **New experiment**, enable
**Model households** and **Model births**, set an annual percentage, then run
the comparison and open **Births**. Mortality has its own switch. From the
repository root, use fresh output directories for this example.

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target whatif whatif_dashboard --parallel 4
./build-release/whatif --births --mortality --birth-probability 0.053 --output results/experiments/population
./build-release/whatif --replay results/experiments/population results/experiments/population-check
python3 analysis/birth_study.py
```

## What the probability means

The input is the chance of at least one birth in a home eligible for all
12 months. In C++, set `scenario.useHouseholds = true` and
`scenario.births.enabled = true`. The field `scenario.births.annualProbability`
accepts a fraction from 0 through 1. The model draws once per eligible home
per month with probability `1 - (1 - annualProbability)^(1/12)`, keyed by
seed, month, permanent household ID and the birth event. Couples share one
draw. A successful draw adds one child. There are no twins, waiting periods
or household size limits. Setting the probability to 1 adds a child every
eligible month.

The initial 5.3% setting is a **synthetic household proxy**. The
[CDC's final 2023 U.S. figures](https://www.cdc.gov/nchs/products/databriefs/db507.htm)
give 54.5 births per 1,000 women aged 15–44. WhatIf has no sex field. For
scale, each household with at least one adult aged 18–44 represents one
reference exposure, regardless of how many adults it contains. Assigning
0.0545 expected births per eligible household-year gives a monthly probability
of 0.0545 / 12 and an annual probability of at least one birth of
`1 - (1 - 0.0545 / 12)^12`, about 5.3%. This assumes the same exposure for
a single adult, a couple and roommates. It excludes minors as parents, ignores
age variation within the band and cannot estimate a national household birth rate.

## Timing, support and comparisons

1. Residents age first. Opening residents retain January birthdays. A child
   born in month 12 turns one in month 24, enters school in month 72, becomes
   eligible for labor transitions at 16 and reaches adult policy eligibility at 18.
2. [Deaths and estates](mortality.md) settle before birth eligibility. A home
   with no surviving eligible adult gets no draw. A newborn faces its first
   mortality draw the following month. The age-zero annual risk is spread over
   the 11 draws before the first birthday using the eleventh root of survival.
3. The first eligible surviving member in household order becomes a parent.
   A linked surviving spouse or partner also becomes a parent. The child gets
   reciprocal family links to parents and their existing children, joins the
   home and participates in existing shared bills with zero initial payer weight.
4. The newborn starts at age zero with no wages, savings, debt or UBI. Ordinary
   household settlement charges child costs once, starting that month. With
   the default settings, food ($125), transport ($50) and healthcare ($50)
   total $225 per child per month before shocks. There is no separate newborn
   housing bill. Mandatory parental support covers the child's shortfall.
   The model omits delivery costs, childcare and parental leave.

Opening IDs are comparable across matched scenarios. Each birth appends a
permanent ID and records the one-based birth month. These IDs depend on prior
births. Compare later arrivals by the same household and birth month when
inspecting simulation state. Treat a missing arrival as unmatched. The dashboard
tracks opening residents only. For aggregate comparisons, use the living
cohort born during the run and report starting residents separately by
subtracting that cohort from the living population.

## Matched study

The [study script](../analysis/birth_study.py) uses the dashboard runner's
`--study` export to include cohort and loan columns even in the two cases
without births. All four cases start with the same 10,000 residents, seed 42,
120 months, household finances, flat 20% tax, no UBI, $1,000 unemployment
benefit, 1% monthly job loss, 25 years of retirement savings as the threshold,
no payroll tax and no public healthcare plan. Births use 5.3% and mortality
uses the SSA 2023 preset where enabled. The script checks each closing count
against opening population plus births minus deaths.

Counts of residents and children refer to year end. Births, deaths, total
consumption and gross new personal and joint loans cover that year only.
Shortfall is the mean monthly share of homes whose take-home income falls
below essential costs. It indicates income stress. Savings and unrestricted
credit can still cover bills, and this measure uses no official poverty line.

| Case | Year | Living | Born during run, alive | Under 18 | Births | Deaths | Consumption ($M) | Shortfall | New loans ($M) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Fixed | 1 | 10000 | 0 | 2117 | 0 | 0 | 201.62 | 40.29% | 13.10 |
| Fixed | 5 | 10000 | 0 | 1582 | 0 | 0 | 209.31 | 39.75% | 23.69 |
| Fixed | 10 | 10000 | 0 | 965 | 0 | 0 | 214.02 | 40.40% | 24.38 |
| Mortality | 1 | 9877 | 0 | 2116 | 0 | 123 | 200.22 | 40.40% | 13.08 |
| Mortality | 5 | 9428 | 0 | 1581 | 0 | 114 | 198.08 | 40.72% | 22.99 |
| Mortality | 10 | 8947 | 0 | 963 | 0 | 89 | 192.10 | 41.72% | 22.98 |
| Births | 1 | 10134 | 134 | 2251 | 134 | 0 | 201.76 | 40.34% | 13.15 |
| Births | 5 | 10671 | 671 | 2253 | 148 | 0 | 210.50 | 40.46% | 24.34 |
| Births | 10 | 11295 | 1295 | 2260 | 108 | 0 | 216.47 | 41.83% | 25.70 |
| Both | 1 | 10011 | 134 | 2250 | 134 | 123 | 200.37 | 40.45% | 13.13 |
| Both | 5 | 10089 | 661 | 2242 | 147 | 116 | 199.26 | 41.45% | 23.61 |
| Both | 10 | 10230 | 1283 | 2246 | 107 | 90 | 194.58 | 43.30% | 24.29 |

Over ten years the combined case recorded 1,292 births and 1,062 deaths.
Nine children born during the run died, leaving 1,283 living arrivals.
The births-only case recorded three more births because the eligible households
can change after deaths. With both processes enabled, the year-ten shortfall
rate was 1.58 percentage points above mortality alone, annual consumption was
$2.48 million higher and new borrowing was $1.31 million higher. These are
single-seed simulation results. The study does not establish how accurately
the household proxy predicts births or hardship in the U.S.

See the [birth and population validation](birth-validation.md) for a 30-seed comparison with held-out rates.
