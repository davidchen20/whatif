# Mortality and estate settlement

Mortality is off by default. In **New experiment**, turn on **Model mortality**
and run the comparison. The **Mortality** view shows survivors, deaths,
estate flows, lender losses and public care. Both policy scenarios use
matched mortality draws. To compare fixed membership with mortality directly,
run the following commands from the repository root using new output paths.

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target whatif --parallel 4
./build-release/whatif --mortality --output results/experiments/deaths
./build-release/whatif --replay results/experiments/deaths results/experiments/deaths-check
```

The CLI comparison uses 10,000 people, 120 months, seed 42 and the default
household settings in both scenarios. In this run 1,053 people died and
8,947 survived. Estates paid $0.745 million to lenders, who wrote off
$13.26 million. Heirs received $13.07 million, and $11.33 million went to
the treasury. Public care cost $0.179 million. These figures depend on the
synthetic starting ages, household links and unrestricted borrowing.
They describe one simulated cohort without births or migration.

## Death timing and data

Set `scenario.mortality = MortalityConfig::ssa2023();` in C++.
The [SSA 2023 period table](https://www.ssa.gov/oact/STATS/table4c6.html)
supplies annual death probabilities by age. The preset uses the arithmetic
mean of male and female probabilities at each age because the model has no
sex field. The resulting rates are a proxy. They remain constant across
calendar years and do not respond to health, income or policy.

For a custom schedule, supply annual probabilities in [0, 1] indexed by
integer age, starting at zero. The last applies to every higher age, including
ages above 119 in the preset. An empty vector disables mortality.
Monthly probability is `1 - (1 - annual_probability)^(1/12)`. Deaths occur
after birthdays and before wages, taxes, benefits and consumption.
The draw uses seed, stable person ID, month and the mortality event key.

The engine retains a slot for each original ID. Use `p.alive()` to filter
`sim.people()`. The death record keeps ID, age and one-based death month.
A tracked person has a final Deceased row with cleared financial balances.
Earlier monthly trace rows and aggregate history remain available. Empty
homes are removed, so household IDs need not match vector positions.

## Model assumptions

- All monthly deaths are selected together. Deceased people cannot inherit
  from each other. The engine converts assets to cash at book value and pays
  personal debt up to the available estate. Lenders absorb residual debt.
- The first surviving tier of recorded relations shares the remainder equally.
  Priority goes to spouses or partners, then children, parents, siblings and
  extended family. Roommates and replacement guardians do not inherit by
  those roles. The treasury receives any unclaimed balance as nontax receipts.
  The individual model has no family links, so all residual estates go there.
- Joint balances remain with the home while an adult survives. Otherwise
  joint savings pay joint debt, residual debt is written off and any surplus
  goes to surviving minors or the treasury. Bills drop deceased participants.
  A missing provider is replaced by a remaining adult. A custom split with
  no adult weight switches to equal adult shares.
- In household mode, an unsupported minor receives a mandatory support
  link from the first surviving adult. If none remain, minors stay together
  and public care covers unmet modeled bills after available resources.
  With partnership transitions enabled, children whose home loses its last
  adult can move to a surviving parent. See the [placement rules](households.md#placement-after-a-caregiver-dies).
  This simplified arrangement omits placement costs and new housing charges.
  Individual mode retains its original independent treatment of minors.

## Accounting

The living count falls by monthly deaths. Cash repayments reduce debt and
go to the external lender. Write-offs reduce debt without moving cash.
Asset sales bring cash from outside. Inheritance and unclaimed estates
transfer cash within the model. Public care raises both government spending
and recipient transfers. The monthly budget balance includes unclaimed
estates separately from tax revenue.

The [mortality tests](../tests/mortality.cpp) check simultaneous deaths,
dependency reassignment, estate priority, complete population loss and
monthly cash and debt reconciliation under high mortality. The rules are
modeling choices and omit wills, probate delays, inheritance tax and
survivor benefits.

The [survival validation report](survival-validation.md) compares the production simulation with constant-risk theory and held-out 2022 period survival.
