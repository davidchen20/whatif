# Comparing scenarios

Use the same seed and population, household, employment and education settings for both runs. Initial population and household generation still use seeded sequential streams. Changing those settings can change which person an ID represents.

## Matched random events

[KeyedRandom](../src/simulation/KeyedRandom.hpp) uses Philox4x32-10 for monthly events. Its two 32-bit key words are the experiment seed and stable event number. The four counter words are person ID, one-based simulation month, draw index and zero. The index defaults to zero. Voluntary support uses the payer ID and indexes by recipient ID. Prior earnings use month zero and index annual decisions by age. Add new event numbers without reusing or renumbering existing ones.

The first 53 output bits give a uniform draw in [0, 1). Normal draws use both halves of the block with Box–Muller. Occurrence and cost have separate event numbers. Disabling medical expenses leaves repair draws unchanged. A different policy can still change eligibility, event thresholds or available funds. Household payment order can affect amounts even when support draws match.

Use the same build and settings for replay. Math libraries and initial population sampling can differ by toolchain. The bundled CSVs predate keyed draws. Regenerate both sides together for a new comparison.

## Configuration validation

Call `scenario.validate()` to check settings without generating a population.
`Experiment::addScenario` calls it automatically and also checks whether
the requested population can be assembled from the permitted household
sizes and age combinations. Invalid settings throw `std::invalid_argument`
with the scenario name and reason. A rejected addition preserves prior results.

- Experiments require positive population size and duration. Standalone
  simulations still support empty populations and zero steps for testing.
- Population age and education weights are relative and need a finite,
  positive sum. Household probability distributions must sum to one within
  1e-9. Every configured custom split needs a positive total adult weight.
- Probabilities must be in [0, 1], including job loss and hiring after
  applying education multipliers. Multipliers above one are allowed if
  the resulting probability is valid.
- Benefit amounts must be finite and nonnegative. The flat rate is checked
  even when using federal taxes. Federal mode checks both filing schedules,
  including deductions, rates and strictly increasing thresholds from zero.
  Payroll and household settings are checked when their modules are enabled.
- Dashboard seeds must be unsigned 32-bit integers. Older requests may omit
  trailing options. If provided, healthcare options must be complete.

Standalone `Simulation::updatePolicy` validates before replacing the current
policy. For example, setting `monthlyUBI = -1` in a scenario called
`candidate` produces `candidate: policy.monthlyUBI must be finite and nonnegative`.
Numeric checks on sampled amounts still run during generation and simulation.
Valid settings alone cannot guarantee every draw fits in a floating-point value.

## C++ example

```cpp
#include "simulation/Experiment.hpp"

int main() {
    Experiment experiment(10000, 42, 120); // people, seed, months
    ScenarioConfig baseline;
    auto ubi = baseline;
    ubi.policy.ubiEnabled = true;
    ubi.policy.monthlyUBI = 1000;

    experiment.addScenario("baseline", baseline);
    experiment.addScenario("ubi", ubi);
    experiment.run();
    experiment.exportResults("results");
}
```

This creates the directory and writes `baseline.csv` and `ubi.csv`, replacing previous exports of those names. Each scenario name must be unique and contain no directory separators. Scenarios store copies of the population, employment, education, shock, policy and living cost settings.

Use `experiment.results("ubi")` to read monthly summaries directly. Adding a scenario clears previous results. Running again replaces the histories. References to those histories are valid only until the next addition or run.

For one simulation, `sim.exportCsv("custom.csv")` writes a chosen filename. Its parent directory must exist. Calling `sim.exportCsv()` still writes `statistics.csv`.

## Experiment bundles

After `experiment.run()`, use `experiment.exportBundle("results/experiments/trial")`
to save a new directory. The existing `exportResults` method remains CSV-only.
Supply a fourth constructor argument to track one person, for example
`Experiment experiment(10000, 42, 120, 7)`. Every scenario uses the same seed.

```text
trial/
  experiment.json
  baseline.csv
  ubi.csv
  people/          (only when tracking a person)
    baseline.csv
    ubi.csv
```

Schema 9 adds `households.partnerships`. Earlier bundles replay with all three
transition probabilities at zero. For a paired sensitivity run:

```sh
./build/whatif --matching-probability .05 --marriage-probability .02 --separation-probability .01 --divorce-probability .005 --output /tmp/whatif-partnerships
```

Compare `fixed.csv` with `partnerships.csv`. The latter counts monthly
cohabitations, separations and divorces, plus marriages when that probability
is positive. Each count represents a couple. The example rates are illustrative.

Schema 8 adds `households.monthlyMarriageProbability`. Older bundles load with a
probability of zero. For a sensitivity run, use `./build/whatif --marriage-probability 0.01`
to compare fixed relationships with a 1% monthly chance of marriage per eligible
cohabiting pair. The rate is a scenario assumption. The marriage scenario reports
new couples married each month in the `marriages` CSV column.

Schema 7 records `households.independentLiving` and its three probability settings.
Earlier bundles load with independent living disabled. Enabled runs export monthly
`departures` and `returns_home` counts. See [independent living](independent-living.md)
for the budget and transfer rules.

Schema 6 adds the household-only `childcare` switch. Schemas 1–5 load with
childcare disabled. Run `./build/whatif --childcare` to compare `fixed` and
`childcare` with the same starting families. With `--births` or `--mortality`,
compare `childcare` with the matching demographic scenario (`combined` if both
are enabled). The dashboard's **Model childcare** toggle applies to both runs.
The `childcare`, `school_expenses` and `other_care` columns report gross monthly
charges. The `childcare_subsidy` column reports the publicly funded subsidy.

Schema 5 adds `births.enabled` and `births.annualProbability` to each scenario.
Schemas 1–4 load with births disabled. Enabling births requires household mode.
The statistics CSV then includes monthly births and deaths, children under 18,
living people born during the run and new borrowing. The tracked ID must belong
to the opening population. See [birth timing and comparisons](births.md).

Schema 4 records the annual mortality schedule. Earlier bundles load with mortality disabled. Schema 3 adds optional monthly labor transitions by age. Older bundles load with an empty transition table. Schema 2 added optional age-specific starting participation rates. Schema 1 bundles load with an empty age table. The corrected age timing can change year-end results when replaying older bundles. The manifest stores the population, seed, month count, optional tracked ID, all
scenario settings including defaults, UTC start time and elapsed simulation
seconds. C++ field names are JSON keys. Enums use their numeric values.
Maps with numeric or enum keys use ordered arrays of key/value pairs. The
manifest is written last. Replay requires the full schema and validates each
loaded scenario. Serialization uses [nlohmann/json 3.12.0](../third_party/nlohmann/LICENSE.MIT),
included with the source for offline builds.

The build record contains the compiler, platform, random generator, Git
commit and model source state. Git fields can be `unknown` outside a checkout.
The model version is a SHA-256 fingerprint of the relative paths and contents
of the C++ files under `src/`. A modified working tree may differ from the
recorded commit. Keep the original source and build environment for exact
reproduction. The bundle does not contain the executable or uncommitted code.

```sh
./build/whatif --replay results/experiments/trial results/experiments/check
```

Replay runs the **current executable** and warns if its model version, compiler,
platform or generator differs. It never checks out code. CSV comparisons
exclude the manifest because timing and build metadata can change. Exit code
0 means every regenerated CSV matched, 2 means a CSV differed or was missing,
and 1 indicates a run or input error. Omit the destination for an automatically
named directory in `results/experiments/`. Existing destinations are refused.

For C++ replay, call `auto copy = Experiment::loadBundle(path);`, then
`copy.run();` and `copy.exportBundle(newPath);`. The CLI performs the byte comparison.

## Browser dashboard

From the repository root, build the dedicated dashboard runner and install the Python dependencies once.

```sh
cmake -S . -B build
cmake --build build --target whatif_dashboard whatif
.venv/bin/python -m pip install -r analysis/requirements.txt
```

Start the dashboard locally with this command.

```sh
.venv/bin/python -m streamlit run analysis/dashboard.py --server.address 127.0.0.1
```

Open http://127.0.0.1:8501. **Saved results** reads monthly exports in `results/` and the original `statistics.csv`. Comparisons use the common time horizon and shared columns. Older exports may have fewer indicators.

**New experiment** compares the default model with your alternative. The baseline uses 20% income tax, no UBI, a $1,000 benefit, 1% monthly job loss probability and 25 retirement savings years. Set a person ID before running to inspect that person's history in both scenarios. Each seed generates a new population, so compare the same ID within a single seed pair. The engine records that one person only. Aggregate CSVs cannot reconstruct individual histories.

Seed pairs start at the requested seed and increment by one. Each scenario line is a monthly mean across runs. Shaded bands are pointwise 95% Student t intervals for each scenario's mean, not intervals for the policy difference or the range of individual outcomes. Very small seed counts yield unstable estimates. The model's synthetic assumptions also affect results.

Runs use temporary files. Under **Monthly data & downloads**, choose
**Download complete experiment** before starting another comparison. The ZIP
contains one folder per scenario and seed, such as `Baseline-42` and
`Alternative-42`. Each contains `experiment.json`, `statistics.csv` and
`people/statistics.csv`. Extract it and pass the parent directory to
`--replay` to run every immediate subdirectory containing a manifest, or pass
one subdirectory to check a single run. Individual CSV downloads include all
seeds for aggregate views and the selected seed for person histories.

Run dashboard checks with `.venv/bin/python -m unittest discover -s tests -p test_dashboard.py` after building the runner.

### Household comparisons

The dashboard opens the saved household baseline and UBI comparison when
available. Both use 10,000 people, 120 months and seed 42. The alternative
adds $1,000 per adult per month. Under **New experiment**, **Model households**
applies to both scenarios. Turn it off to reproduce the individual model.

**Households** appears when all selected exports include household data.
The view compares pooled income against essentials for each home, plus
adult coverage before and after person-to-person transfers. Pooled coverage
assumes all members could share income, even roommates. Actual transfers
follow the [household support rules](households.md). Support paid counts
each payment once. Housing costs avoided compares monthly housing charges
with charging every adult separately at their current standard. It excludes
utilities and does not estimate a separate simulation's outcome.

Joint savings and debt are population totals. Household net worth sums
personal and joint balances once per home before taking the median.
**Person** reports personal balances, housing contributions, net support and
net joint transfers. Positive transfers mean cash received.

### Federal income tax experiments

Under **New experiment**, choose **Income tax model**. The default retains
flat taxation. To isolate the effect of federal taxation, choose **US federal
2026 in alternative**, set monthly UBI to zero and leave other controls at
baseline values. Choose **US federal 2026 in both** to compare UBI policies
under the same progressive schedule.

In C++, set `scenario.policy.tax.model = IncomeTaxModel::Federal2026`.
The schedules in TaxConfig use the [IRS 2026 ordinary income tables and base
standard deductions](https://www.irs.gov/irb/2025-45_IRB) for singles and
married couples filing jointly. Spouse links identify joint returns. All
others use the single schedule, including all agents in individual mode.
Schedules stay constant across years. Use one tax model per run.

The model includes wages, ordinary investment income and
[unemployment benefits](https://www.irs.gov/individuals/employees/unemployment-compensation).
It assumes simulated UBI is exempt. Flat mode retains wages and investment
income only. The progressive approximation omits credits, dependent and senior
deduction adjustments, itemization, special investment rates, other filing
statuses, payroll taxes and state taxes.

Month one begins a tax year. Each month annualizes year-to-date income,
applies the deduction and brackets, then prorates annual liability by elapsed
months. Spouses split cumulative liability in proportion to year-to-date income.
Only the change in liability enters monthly taxes and revenue. Negative amounts
represent refunds. Month twelve reconciles to modeled annual tax. This is a
simulation convention, not a payroll withholding calculator.

### Payroll taxes and retirement benefits

Select **Payroll taxes & Social Security** under **New experiment**. Choose
**Alternative only** with UBI set to zero and identical income tax schedules
to isolate payroll and retirement policy. For UBI comparisons, select
**Both scenarios**. The program defaults to off. Set
`scenario.policy.payroll.enabled = true` in C++ before starting a run.
Keep the program settings fixed for the run.

The [IRS payroll rates](https://www.irs.gov/taxtopics/tc751) apply to wages.
Employees and external employers each pay 6.2% Social Security up to the
[2026 annual wage base](https://www.ssa.gov/cola/factsheets/2026.html)
of $184,500 and 1.45% Medicare without a cap. Employee-only additional
Medicare withholding is 0.9% of wages above $200,000 per worker. The model
omits filing-status reconciliation and self-employment tax. Employer payments
enter the government from the external sector and never reduce personal cash.

Workers earn up to four [credits per year](https://www.ssa.gov/benefits/retirement/planner/credits.html)
at $1,890 each. The model automatically claims at age 67 with 40 credits,
including for workers who remain employed. Benefits use the
[highest 35 completed years](https://www.ssa.gov/benefits/retirement/planner/stopwork.html)
of capped wages, zero-filled, with the
[2026 benefit formula](https://www.ssa.gov/oact/cola/piaformula.html) applied
to every cohort. Benefit payments are untaxed in this model. All parameters
stay in 2026 dollars. There is no wage indexing, COLA or early or delayed claim adjustment.

Starting histories are synthetic. Each person draws a career wage from the
employment distribution. From age 22 until the earlier of simulation start
or claim age, each year has a 75% work probability and the configured
part-time probability. Prior work and part-time draws are keyed separately for each person and age. Disable with `policy.payroll.estimatePriorEarnings = false`
to count only simulated earnings.

The Payroll view reports monthly amounts. Employer contributions are a subset
of combined revenue. Social Security balance subtracts worker retirement payments
from total Social Security receipts. Survivor and disability payments are absent.
Healthcare coverage is configured separately. All receipts enter the same treasury. Changes in
government debt therefore cannot establish program solvency.

### Healthcare coverage

In **New experiment**, turn on households, select **US federal 2026 in both**
and **Both scenarios** for payroll. Set monthly UBI to zero. Under **Healthcare
coverage**, choose **Medicare-style** for the baseline and **Universal** for
the alternative. Set the same public share to isolate eligibility. Set the
alternative to 100% to remove patient charges for all modeled care.

```cpp
ScenarioConfig baseline;
baseline.useHouseholds = true;
baseline.policy.tax.model = IncomeTaxModel::Federal2026;
baseline.policy.payroll.enabled = true;
baseline.policy.healthcare = {HealthcareModel::Medicare, 65, .80, 0};
auto universal = baseline;
universal.policy.healthcare.model = HealthcareModel::Universal;
universal.policy.healthcare.publicShare = 1.0;
universal.policy.healthcare.wageTaxRate = 0.0;
```

Coverage defaults to off. The age-based preset takes inspiration from
[Medicare cost sharing](https://www.medicare.gov/basics/costs/medicare-costs).
Its age threshold and single payment fraction simplify real eligibility and
benefits. Universal coverage ignores age. Neither includes premiums, deductibles,
service exclusions, private insurance or changes in utilization. Existing
synthetic costs represent gross provider bills. Individual mode has no routine
child costs. Household mode includes them. Medical shocks currently affect
adults only. Repairs and other shocks remain private expenses.

The government pays providers directly before household sharing. Patient
liability includes the unpaid portion of routine care and medical shocks.
Fixed shared bill overrides apply after coverage. Public payments are outside
personal cash income and household consumption. The Healthcare view reports
monthly amounts. Total healthcare sums public payments and patient liability.
Coverage counts eligible people with a positive public share even without claims.

The optional extra wage tax is an employee-only fraction of all wages,
independent of payroll settings. The healthcare funding balance compares
Medicare payroll receipts plus this levy with public healthcare spending.
All transactions use one treasury. General revenues or borrowing can cover a
shortfall. The government budget balance also includes other public programs.

### Saved universal healthcare comparison

Run `cmake --build build --target whatif && ./build/whatif --healthcare`
from the repository root to regenerate only `results/medicare.csv` and
`results/universal_healthcare.csv`. In Saved results, select `medicare.csv`
as the reference, then open Healthcare.

The two runs use 10,000 people, seed 42, 12 months, households, 2026 progressive
income tax, payroll taxes, Social Security and no UBI. The reference pays
80% of modeled medical costs from age 65. The alternative pays 100% for
everyone and adds a 3% employee wage tax. Differences reflect both the
coverage change and its financing.

### Ask this experiment

Install the dependencies in `analysis/requirements.txt` and set an API key
in the dashboard server's environment before starting Streamlit.

- Set `GEMINI_API_KEY` to use Gemini. The default is `gemini-3.5-flash-lite`,
  which Google lists on its [free tier](https://aistudio.google.com/docs/pricing#gemini-3.5-flash-lite).
  Set `WHATIF_GEMINI_MODEL` to choose another Gemini model with function calling.
- Set `OPENAI_API_KEY` to use OpenAI. Set `WHATIF_ASSISTANT_MODEL` to override
  the default `gpt-5.4-mini` with another Responses API model with function calling.

If both keys are set, the dashboard uses Gemini. A failed Gemini request stays
with Gemini. Quotas and billing depend on the project associated with the key.

Open **Ask this experiment** above the charts. Try “How did the household
essentials shortfall rate change by month 120?” The panel displays the monthly
summaries and source files used for the answer. Live comparisons use matched
seeds and report 95% intervals when there are at least two pairs. Saved CSV
comparisons are descriptive, and saved exports have no verified run settings.

Each question is independent. The dashboard sends the question, queried monthly
summaries, and available scenario settings to the selected provider. The assistant
can access aggregate indicators shown in the dashboard.

For “Who benefited most?”, run a new comparison. The assistant can query
the same **Who is better off?** analysis shown below the charts. It can rank
starting employment groups by mean change in personal net worth or by the
share gaining more than $100. To isolate UBI, keep the other policy settings
the same in both scenarios.
