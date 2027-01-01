# Birth and population validation

Run `.venv/bin/python analysis/birth_validation.py` from the repository root. The script builds the dashboard runner and simulates 30 independent seeds, each starting with 5,000 people, for ten years. Births and the SSA 2023 mortality preset are enabled, with default household settings. Migration is off. Monthly population balance is checked for every seed. The same settings are described in the [birth study](births.md).

Rates are annual births or deaths per 1,000 residents. The denominator is the sum of the average opening and closing population in each month, divided by 12. The report gives means and 95% Student t intervals across seeds. The interval measures variability between simulations.

Before running the study, we chose provisional first-year plausibility ranges of 8–14 births and 6–14 deaths per 1,000 residents. These broad judgment calls allow for a synthetic age and household composition. They are not statistical confidence intervals or official standards. The reference is the held-out 2022 U.S. rate of 11.0 births and 9.841 deaths per 1,000 residents. The birth setting was informed by 2023 fertility data rather than the 2022 crude birth rate. The 2022 death rate reflects pandemic conditions while the model uses 2023 rates. [CDC birth data, table 1](https://www.cdc.gov/nchs/data/nvsr/nvsr73/nvsr73-02.pdf) · [CDC death data](https://www.cdc.gov/nchs/data/nvsr/nvsr74/nvsr74-04.pdf)

The opening population and household mix are synthetic. The model draws births per eligible household rather than per woman. A match in the overall birth rate does not validate fertility by age, household type or sex. Later years use the same reference only for context because the simulated population's age structure changes. No claim about national population growth follows from this closed-population experiment.

## Results

| Year | Measure | 2022 U.S. | Simulation | 95% interval | Provisional range | Result |
|---:|---|---:|---:|---:|---:|---|
| 1 | Birth Rate | 11.00 | 13.18 | 12.60–13.75 | 8.0–14.0 | Within range |
| 1 | Death Rate | 9.84 | 11.75 | 11.18–12.33 | 6.0–14.0 | Within range |
| 5 | Birth Rate | 11.00 | 12.39 | 11.89–12.90 | 8.0–14.0 | Context |
| 5 | Death Rate | 9.84 | 10.26 | 9.66–10.86 | 6.0–14.0 | Context |
| 10 | Birth Rate | 11.00 | 11.79 | 11.25–12.34 | 8.0–14.0 | Context |
| 10 | Death Rate | 9.84 | 10.51 | 9.99–11.03 | 6.0–14.0 | Context |

Mean closing population (opening 5,000): Year 1: 5,007; Year 5: 5,057; Year 10: 5,105
