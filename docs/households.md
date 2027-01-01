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

## Marriage during a run

After deaths, births and scheduled moves, each surviving pair of adult partners
sharing a home can marry. A draw keyed to the month and both IDs determines
the outcome. Marriage updates both relationship links before tax and support
settlement. Under progressive taxation the couple's combined year-to-date
income determines accrued joint tax, with credit for earlier withholding.
Each partner takes on the scenario's spousal support obligation. Household
membership, parentage and ownership of savings, assets and debt carry forward.

### Matching and moving in

Each month, an unpartnered adult who is the sole adult in their home can enter
the pool with the scenario's matching probability. Dependents accompany the
adult. A seeded random ordering pairs adjacent candidates. An unpaired adult,
a directly linked pair, or a pair with a known common ancestor waits until a
later month. Parent IDs survive deaths and moves. The simulator uses recorded
kinship and has no geography, preferences or marriage-market calibration.

The lower-ID adult's home ID survives the merge. Joint savings and joint debt
are added separately. Personal accounts and parentage stay with their owners.
The new household draws shared bill categories from the scenario settings,
with equal contributions from participating adults. This replaces both former
homes' bill arrangements. Matching alone creates reciprocal partner links.
The pair first becomes eligible for marriage or separation the following month.

### Separation, divorce and children

A monthly separation draw applies to partners and a divorce draw applies to
spouses. Dissolution takes precedence over marriage. Both adults become
eligible for matching again the following month. The lower-ID adult keeps
the home. This tie-break gives repeatable outcomes and favors the
lower-ID adult for both housing and custody. The other adult receives a
new home ID and an equal per-adult share of the old home's joint savings
and debt in their personal accounts. Personal assets and debts stay with
their owner. The original home keeps its outstanding bills with repaired
participant and payer lists. The new home uses the shared-bill rule above.

A child follows the departing adult when that adult is their only resident
parent or guardian. Where caregivers remain in both homes, the child stays
in the original home. Parent and guardian links survive the split. A
nonresident parent can still pay the child's unmet costs under the existing
support rules. Childcare subsidy eligibility uses the income in the child's
home. Former partners have no spousal support obligation. This model uses
one primary residence per child and omits alimony, court-ordered payment
schedules, moving fees and visitation.

Progressive filing uses the relationship in force that month. After divorce,
each adult accrues tax individually on their own year-to-date income, with
credit for the amount already withheld in their name. Removing the partnership
also removes the former partner's estate priority. Children retain inheritance
eligibility in either home. Survivor benefits are outside the model.

### Placement after a caregiver dies

With matching, separation or divorce enabled, a surviving parent or guardian
in the child's home continues as caregiver. If another adult remains but
there is no resident caregiver, the first remaining adult becomes a guardian.
If the home loses its last adult, the child joins their living nonresident
parent with the lowest ID when one is recorded. Otherwise the child stays
in public care. Siblings can go to different homes under this rule. The
former home's joint estate settles before placement. The model omits placement
costs and extended-family foster placements.
