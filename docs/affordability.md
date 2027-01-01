# Can households cover essentials?

This historical study predates the [age correction and baseline checks](baseline.md).
Rerunning it with the current engine changes year-end snapshots.

At month 120, **49.6% of adults had less take-home income than their share
of essentials**. Adults outside the labor force accounted for 18,771 of
22,565 shortfalls (83.2%). They all had zero take-home income. Of those
18,771 adults, 10,152 were ages 25–64. This is the first group to investigate
before adjusting the cost of living.

These are simulated results from five matched seeds (42–46), 10,000 people
per seed and 120 months per run. Each seed ran the default household model
and four independent variations. The baseline uses 20% flat income tax,
$1,000 monthly unemployment benefits, no UBI and no payroll or public health
program. Rates and medians in the tables are unweighted means of seed-level
estimates. Counts in the text pool the five runs. The older saved example
in the README predates keyed randomness.

## Who is short at month 120?

| Employment status | Median take-home | Median essentials | Short before support | Short after support | Took a personal loan this month |
|---|---:|---:|---:|---:|---:|
| Employed | $3,063 | $1,800 | 11.7% | 13.2% | 5.4% |
| Unemployed | $1,000 | $1,140 | 56.1% | 57.0% | 12.8% |
| Outside labor force | $0 | $450 | 100% | 74.5% | 60.8% |
| Retired | $0 | $788 | 100% | 100% | 0% |

The model pays unemployment benefits only to people classified as unemployed.
An adult outside the labor force has a 0.5% monthly chance of starting to
search. At a constant probability, the chance of never starting over 120
months is about 55% (0.995 raised to 120). This is a model assumption.
The baseline also omits Social Security income. All 108 retirees were short
on income, yet none borrowed personally in the final month. The retirement
rule selects people with substantial savings.

After support, the shortfall rate was 59.4% at ages 18–24, 41.7% at 25–34,
40.6% at 35–44, 38.3% at 45–54, 35.3% at 55–64 and 36.0% at ages 65+.
Rates by living standard were 56.0% for low, 10.2% for middle and 16.9% for
high. Living standard adjusts to earnings over time. These differences do
not isolate the effect of spending choices.

At the household level, 39.1% could not cover combined essentials even with
full income pooling. That figure was 99.9% for homes without a wage earner,
35.4% with one and 3.0% with two or more. Among one-adult homes with children
it was 56.1%. The model records household membership, which alone cannot
establish legal or custodial parent status.

## How long do gaps last?

For the 39,370 people already adults in month 1, a spell is an uninterrupted
run of months with a gap of at least one cent after support. The one-cent
cutoff avoids counting rounding residue. Twelve months is an exploratory
threshold. A recovery means one month without a gap after a spell.

| Longest spell during 120 months | Share of original adults | Ever depleted personal savings | Ever borrowed personally |
|---|---:|---:|---:|
| None | 9.5% | 4.4% | 2.5% |
| 1–11 months | 35.7% | 38.6% | 32.0% |
| 12+ months | 54.8% | 79.3% | 76.4% |

The average adult in this cohort spent 47.1 months below essentials. At
month 120, 26.6% had an ongoing spell of at least a year. Depletion means
crossing from at least one cent to less than one cent. Borrowing measures
new principal, excluding opening debt. These events can occur outside a
shortfall spell. Tuition and unexpected expenses can also trigger borrowing.

## What changes when wages or housing costs move?

Each alternative changes one parameter relative to its matched baseline.
The wage multiplier affects initial wages and new hires. The housing
multiplier affects every living standard and can change retirement decisions.
The range shows the smallest and largest paired differences across seeds.

| Assumption | Adults short after support | Change in percentage points (range) | Homes short with pooling | Original adults with a 12+ month spell |
|---|---:|---:|---:|---:|
| Baseline | 39.91% | — | 39.09% | 54.85% |
| Median wage −20% | 50.53% | +10.63 (+10.31 to +11.09) | 55.47% | 67.03% |
| Median wage +20% | 34.65% | −5.26 (−5.78 to −4.90) | 29.68% | 47.65% |
| Housing −20% | 36.51% | −3.39 (−3.76 to −3.16) | 33.23% | 50.45% |
| Housing +20% | 44.06% | +4.15 (+4.02 to +4.37) | 45.59% | 60.03% |

All five seeds agreed on the direction of each change. These are local
sensitivity checks. Five seeds cannot establish real-world policy effects
or validate these parameters.

## Why can support increase the measured rate?

In month 1, 370 adults fell below essentials after sending net support while
132 crossed above the threshold. The rate rose from 47.22% to 47.83%.
The [settlement rules](../src/systems/HouseholdSystem.cpp) allow payments from
savings and assign uncovered child costs to parents. The indicator uses
current income plus net support and excludes savings. A payer can therefore
cover a bill and still count as short. By month 120, 5,323 adults crossed
above the threshold and 928 fell below it.

Household borrowing rose from 7.9% of homes in month 1 to 43.3% in month 120,
even as the after-support rate fell. Median household debt rose from $1,679
to $21,726. Personal and joint balances are counted once in household
totals. The model allows borrowing to cover deficits without credit limits,
so the income gap does not measure actual missed purchases.

## Measurement caveats and next check

Essentials include housing, utilities, food, transportation and routine
out-of-pocket healthcare after bills are split. The adult indicator adds
net person-to-person support only. The household indicator pools all members'
take-home income, including minors. Both exclude new borrowing, savings,
joint transfers, tuition, shocks, discretionary spending and debt payments.

The earlier engine settled expenses before year-end aging and collected statistics
afterward. In month 120, 497 people just turned 18 and only 1.2% of them were
short after support under the child rules. Excluding those 497 changes the
pooled adult rate from 39.91% to 40.34%. The diagnostic preserves dashboard
timing. A follow-up should align eligibility and reporting ages, then test
labor force entry and sources of nonwage income against independent data
before changing defaults.

## Reproduce the study

Run from the repository root with the dashboard Python dependencies installed.
Use a new output root each time. The C++ runner refuses existing seed folders.

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target whatif_affordability whatif --parallel 4
root=results/experiments/affordability-run
for seed in 42 43 44 45 46; do
    ./build-release/whatif_affordability "$root/seed-$seed" "$seed" 10000 || break
done
.venv/bin/python analysis/affordability.py "$root"
./build-release/whatif --replay "$root/seed-42/experiment" "$root/check-42"
```

Each seed folder contains a replayable five-scenario experiment and adult and
home snapshots. Replay checks the five monthly CSVs. Rerun the diagnostic
executable to regenerate the two snapshot files. Snapshots cover baseline
months 1, 2, 3, 12, 60 and 120 and alternative month 120. The runner checks
reconstructed lending against external lender flows every month.

The Python report checks snapshots against the engine's strict shortfall
rates and writes four tables. Rates are fractions except columns ending in
`_delta_pp`. The study used GNU 13.3.0 on Linux x86_64 and source fingerprint
`47f42450b6d0fecb2ce50fceed0ac951b6f2836aa1ac7f649990767be2d2dd16`.

- `snapshots.csv` contains per-seed rates, transfers across the threshold and paired changes.
- `adult_groups.csv` groups by employment, age, living standard, student status and take-home income decile. Equal incomes are ordered by person ID, so several lower deciles can all have zero income.
- `household_groups.csv` groups by composition, number of wage earners and one-adult homes with children.
- `duration.csv` follows the original adult cohort by longest spell and final employment status. The final job category does not describe every month of a person's history.
