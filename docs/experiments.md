# Comparing scenarios

Use the same population, employment and education settings to start both scenarios with the same people and jobs. Each run resets the seeded random streams. As behavior diverges, later events can differ between scenarios.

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

## Browser dashboard

From the repository root, build the dedicated dashboard runner and install the Python dependencies once.

```sh
cmake -S . -B build
cmake --build build --target whatif_dashboard
.venv/bin/python -m pip install -r analysis/requirements.txt
```

Start the dashboard locally with this command.

```sh
.venv/bin/python -m streamlit run analysis/dashboard.py --server.address 127.0.0.1
```

Open http://127.0.0.1:8501. **Saved results** reads monthly exports in `results/` and the original `statistics.csv`. Comparisons use the common time horizon and shared columns. Older exports may have fewer indicators.

**New experiment** compares the default model with your alternative. The baseline uses 20% income tax, no UBI, a $1,000 benefit, 1% monthly job loss probability and 25 retirement savings years. Set a person ID before running to inspect that person's history in both scenarios. Each seed generates a new population, so compare the same ID within a single seed pair. The engine records that one person only. Aggregate CSVs cannot reconstruct individual histories.

Seed pairs start at the requested seed and increment by one. Each scenario line is a monthly mean across runs. Shaded bands are pointwise 95% Student t intervals for each scenario's mean, not intervals for the policy difference or the range of individual outcomes. Very small seed counts yield unstable estimates. The model's synthetic assumptions also affect results.

Runs use temporary files. Download the monthly data before closing the session or launching a new comparison. Downloads include all seeds for aggregate views and the selected seed for person histories. Saved CSVs stay unchanged.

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
