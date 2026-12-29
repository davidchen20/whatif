# Household scenario settings

These are initial population targets. Household mode is opt-in.
Scenarios own independent copies of the settings.

```cpp
ScenarioConfig baseline;
baseline.useHouseholds = true;
auto independent = baseline;
independent.households.finance.sharedDebtProbability = 0.0;
independent.households.support.dependentAgeLimit = 21;
```

The [2024 Census Bureau CPS summary](https://www.census.gov/newsroom/press-releases/2024/families-and-living-arrangements.html)
reports 29% one-person households and about 64% family households. Both size
and type use 29% for singles. As a rough proxy, couples, other families and
multigenerational households divide the 64% family share. Roommates represent
the remaining 7%. This simplifies unmarried partnerships and other living arrangements.

All finer splits, age profiles, financial arrangements and support parameters
are synthetic. The [2022 Survey of Consumer Finances](https://www.federalreserve.gov/publications/files/scf23.pdf)
reports family holdings. Family ownership alone does not establish joint ownership.
The joint account probabilities enable arrangements and imply no opening balance.

Distributions sum to one, including each household type's strategy distribution.
Size and child count keys are exact. Children counts apply to family households
including those without dependent children. Age and age gap bands end just before
the next key, with an open final band. Partner gaps are absolute years.
Keep single-person shares consistent when overriding both tables.
Missing expense categories are private. Sharing probabilities are independent
settings per category, so they need not sum to one. The support cap applies only
to voluntary assistance. Parent obligations end at the configured age threshold.

## Coordinated generation

```cpp
#include "generators/HouseholdGenerator.hpp"

auto population = HouseholdGenerator::generate(10000, 42, ScenarioConfig{});
```

The result owns people, households and directed relationships. IDs index
their respective vectors.

Household size and type are fitted together using iterative proportional
fitting. Child count weights are tilted toward the population's under-18
share. Age bands and gaps guide sampling among eligible members. These are
soft targets. Exact population size, one home per person and at least one
supporting parent for each minor take precedence. Impossible sizes throw
std::invalid_argument. Parent age gaps are at least 18 years. Marriage rates
select spouse versus unmarried partner among pairs, so they do not guarantee
the same married share among all adults.

The first adult supplies a reference education draw. Partners reuse it with
probability 0.35 and relatives with probability 0.20, subject to age limits.
Partner log-wage shocks have correlation 0.25. These are synthetic defaults.
This creates family resemblance at initialization, including between adult
generations. Children's school progression remains governed by EducationSystem.
There is no parental wealth effect on graduation.

One savings and one debt draw per home use PopulationConfig. Each enabled
joint account receives half by default. Adults divide the rest equally.
Minors start with zero balances. Expense groups initially include all members,
with amounts left at zero for monthly pricing. The first adult is the default
single provider. Generation does not make payments or apply voluntary support.

## Monthly settlement

Set `scenario.useHouseholds = true` before adding an Experiment scenario.
For direct runs, pass the household config as the final argument.

```cpp
Simulation sim;
sim.initializePopulation(10000, 42, {}, {}, {}, {}, HouseholdConfig{});
sim.run(120);
```

Household mode changes both initial wealth allocation and monthly spending.
Use the same mode and seed on both sides of a policy comparison. The dashboard enables household mode by default for new comparisons.

- Taxes, benefits and shocks are calculated before splitting expenses. Housing
  and utilities each cost the highest participating adult's monthly amount once.
  Utilities default to zero. Other shared costs sum participants' bills.
  A fixedAmount overrides pricing. Nonparticipants retain individual costs.
  Each person can join at most one group per category. Taxes, discretionary
  purchases and debt repayments are settled separately.
- Children incur half the low-tier food, transport and healthcare costs by
  default. Only adults contribute to shared bills. Equal, after-tax income,
  designated provider and custom splits are supported. If nobody has positive
  after-tax income, the income split uses equal shares. Custom weights follow
  participant order, with minors excluded before normalization. Generated custom
  arrangements require customWeightsBySize for each participating home size.
- After personal savings, shortfalls trigger mandatory then voluntary support
  along directed links in stored order. A donor's voluntary cap applies across
  recipients for the month. Parents divide any uncovered minor deficit equally.
  Adult recipients may still borrow. Parental obligations expire at the
  dependency threshold. Household membership stays fixed as people age.
- Joint savings then joint borrowing cover remaining deficits up to each
  adult's shared bill. Joint debt payments are proportional to adults' repayment
  capacity in months without new joint loans. An optional joint deposit uses
  a fraction of remaining positive cash flow when there is no shared shortfall.
  Personal debt repayment and discretionary spending follow.
- Internal transfers affect cash flow and leave reported income unchanged.
  Statistics attribute joint balances equally to current adults. The essentials
  shortfall measure compares individual after-tax income with assigned costs
  before support. It does not measure household poverty.
