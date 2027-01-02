# WhatIf

WhatIf is an agent-based economic simulator for exploring how policy changes affect people, households, and government finances. A C++20 engine follows a synthetic population month by month. A Streamlit dashboard lets you compare scenarios and trace one person's income, spending, and debt across both runs.

![WhatIf dashboard comparing median net worth, unemployment, income inequality, and government debt over 120 months](docs/images/baseline-vs-ubi.png)

*The dashboard shows the individual model with and without UBI. The example below uses the household model.*

## What happens if every adult receives $1,000 a month?

The dashboard opens with two saved simulations of 10,000 people over ten years. Both start with seed 42. One adds a monthly universal basic income (UBI) of $1,000 per adult.

| Month 120 | [Baseline](results/household_baseline.csv) | [With UBI](results/household_ubi.csv) |
| --- | ---: | ---: |
| Households whose pooled income falls short of essentials | 38.1% | 13.1% |
| Adults still short of essentials after household support | 39.4% | 9.9% |
| Median household net worth | $15,488 | $132,935 |
| Government debt | $0 | $517.6 million |

The saved examples predate [keyed random draws](docs/experiments.md#matched-random-events). New runs with seed 42 will give different results.

These figures describe one simulated population under the model's assumptions. They shouldn't be used as real-world forecasts. The first row assumes everyone in a home can pool income. The second counts transfers that actually occur under the [household support rules](docs/households.md).

## Why are so many adults below essentials?

The [age-dependent employment study](docs/lifecycle.md) compares direct hiring, job search and retirement across age groups with and without Social Security.

The [corrected baseline study](docs/baseline.md) checks labor participation, retirement income and credit exposure. In the earlier [five-seed household study](docs/affordability.md), adults outside the labor force accounted for 83% of individual shortfalls before support at month 120. The study tracks how long gaps last, when people borrow and how outcomes change with wages and housing costs.

## Explore the saved results

You can open the included comparisons with Python alone. Run these commands from the repository root in a POSIX shell. Python 3.12 was used for testing.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r analysis/requirements.txt
.venv/bin/python -m streamlit run analysis/dashboard.py --server.address 127.0.0.1
```

Open [localhost:8501](http://127.0.0.1:8501) and select **Households** to explore the example above. Under **Saved results**, choose `medicare.csv` and `universal_healthcare.csv` to compare public spending and out-of-pocket costs.

## Ask questions about an experiment

Open **Ask this experiment** above the charts to ask questions such as “How did household affordability change over time?” or “Which starting employment group benefited most?” The assistant uses read-only queries to retrieve simulation metrics and includes the tables and source files behind its answers.

![WhatIf experiment assistant answering a question about which starting employment group benefited most, with the supporting comparison table](docs/images/experiment_assistant.png)

*In this one-seed example, adults who started out unemployed had the largest average gain in personal net worth among the groups with results.*

Set `GEMINI_API_KEY` or `OPENAI_API_KEY` in the terminal before starting Streamlit. The dashboard uses Gemini when both keys are set. The selected provider receives your question, available scenario settings, and queried summaries. See the [assistant setup guide](docs/experiments.md#ask-this-experiment) for model settings.

Use saved results for questions about aggregate indicators. Run a new comparison to ask about starting employment groups or compare outcomes across matched seeds. To isolate a policy's effect, change only that policy between scenarios.

## Run your own experiment

Install CMake 3.16 or newer and a C++20 compiler. In a second terminal, build from the repository root. The dashboard looks for its runner in `build/`.

```sh
cmake -S . -B build
cmake --build build --parallel
```

1. Select **New experiment** in the dashboard. Choose a population, time horizon, and starting seed.
2. Change one policy at a time. For example, set monthly UBI to zero and choose **US federal 2026 in alternative** to compare progressive income tax with the default flat tax.
3. Choose a person ID before running to follow that person in both scenarios. Compare IDs within the same seed because each seed generates a different population.
4. Open **Monthly data & downloads** and choose **Download complete experiment** to save both scenarios, every seed and the tracked histories. Unzip it before replay. Individual CSV downloads are still available.

With multiple seeds, the charts show monthly averages and 95% confidence intervals for each scenario’s mean. The live comparison table reports the average final-month difference across matched seeds (second scenario minus first) and its 95% Student t confidence interval. The interval requires at least two pairs.

The live comparison includes a **Who is better off?** table for adults grouped by
their starting employment status. It compares their final personal net worth
across matched scenarios. Better or worse means a difference greater than $100.
Each seed has equal weight, and intervals describe uncertainty across seeds.
The table counts people who die or emigrate in either scenario separately.
Personal net worth excludes shared household balances.

### Model mortality

In **New experiment**, turn on **Model mortality** for both scenarios. The
**Mortality** view tracks survivors and estates. Use
`./build/whatif --mortality` to compare fixed membership with mortality.
[Death timing and inheritance rules](docs/mortality.md) explain the assumptions.

### Model independent living

In **New experiment**, enable **Model households** and **Model independent living**.
Use `./build/whatif --independent-living` for a matched CLI comparison. The
[model rules](docs/independent-living.md) explain when adults can leave, when
parents can help across homes, and how a sustained shortfall can trigger a return.

### Model births

In **New experiment**, enable **Model households** and **Model births**.
Run the comparison and select **Births** for monthly arrivals, deaths,
living population and child counts. Births and mortality can run independently.

Use `./build/whatif --births` for fixed and births-only scenarios. Add
`--mortality` to include mortality-only and combined scenarios. Set
`--birth-probability 0.053` to specify an annual probability as a fraction.
The [birth model and matched study](docs/births.md) explain the household proxy.

### Model childcare

Enable **Model households** and **Model childcare** to see monthly costs and
subsidies in **Childcare**. Use `./build/whatif --childcare` to compare the same
families with and without [age-specific dependent expenses](docs/childcare.md).

### Save and replay a comparison

Use fresh directory names for both commands. These commands leave the saved dashboard examples untouched.

```sh
./build/whatif --healthcare --output results/experiments/health
./build/whatif --replay results/experiments/health results/experiments/health-check
```

Replay compares the new CSVs byte for byte with the originals. You can also pass an extracted dashboard ZIP directory to `--replay`. See [experiment bundles](docs/experiments.md#experiment-bundles) for the file format and limits.

### Command line

Both commands use seed 42 and 10,000 people. Run them from the repository root. **Each command overwrites its corresponding CSVs in `results/`** and saves a separate bundle under `results/experiments/`. Use `--output DIR` to write only a new bundle.

| Command | Comparison | Output files |
| --- | --- | --- |
| `./build/whatif` | Individual model, baseline vs. $1,000 monthly UBI over 120 months | `baseline.csv`, `ubi.csv` |
| `./build/whatif --healthcare` | Household model, Medicare vs. universal coverage over 12 months | `medicare.csv`, `universal_healthcare.csv` |

The opening household example uses separate saved files. See [Comparing scenarios](docs/experiments.md) for custom C++ experiments, tax schedules, payroll, and healthcare settings.

## How the model works

- [People](docs/person-model.md) move through education, employment, and retirement. Earnings, taxes, benefits, healthcare costs, and unexpected expenses affect their monthly balances.
- [Households](docs/households.md) share housing costs and can transfer money between members or use joint accounts.
- [Configuration](src/config/) defines the assumptions. [Simulation systems](src/systems/) apply the monthly rules, and [statistics](src/statistics/) summarize the results for export.

## Tests

See the [monthly accounting audit](docs/accounting.md) for balance checks and their limits.

After building the project and installing the dashboard dependencies, run both suites from the repository root.

```sh
(cd build && ctest --output-on-failure)
.venv/bin/python -m unittest discover -s tests -p 'test_*.py'
```

### Migration

Use the dashboard's **Model migration** control or run
`build/whatif --monthly-arrivals 12 --emigration-probability 0.001 --output migration-run`.
Both controls default to zero. At the start of each month, each resident household
(or person in individual mode) has the specified chance of leaving. The model then
admits the requested number of people using the scenario's opening age, education,
employment, family and financial distributions. These are synthetic assumptions.
In household mode the configured household sizes must be able to fill the arrival count.

Migration CSVs report opening and closing population, births, deaths, immigrants
and emigrants. Incoming and outgoing assets include personal assets, savings and
joint savings. Debt includes personal and joint liabilities. The starting-cohort
columns count original residents still present and sum their monthly income.
Population and total income cover all current residents. Traces end at emigration.
