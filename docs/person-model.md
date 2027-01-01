# Person Model Specification

## Overview

A `Person` represents an individual agent in the economic and public policy simulation. Each agent has an identity, financial state, personal characteristics, behavioral preferences, and employment state. These attributes allow the simulation to model how policies affect different individuals and how individual decisions contribute to aggregate economic outcomes.

### Conventions

- Time advances in monthly simulation steps.
- Monetary values are expressed in a consistent currency (e.g., USD).
- Income and expenses are monthly flows; assets, savings, and debt are balances at a point in time.
- Normalized characteristics range from 0.0 to 1.0, inclusive. They are modeling abstractions, not validated measures of human ability, health, or happiness.
- A value of `-1` represents an unassigned identifier.

## EducationLevel

Represents the highest completed educational qualification. Education is distinct from skill: qualifications may influence productive ability and job eligibility, but do not determine either on their own.

| Value | Description |
|---|---|
| `None` | No completed formal educational qualification. |
| `Primary` | Completed primary education. |
| `SomeHighSchool` | Attended secondary education without completing high school. |
| `HighSchool` | Completed high school or an equivalent qualification. |
| `Vocational` | Completed vocational or trade training. |
| `Associate` | Completed an associate degree or equivalent. |
| `Bachelor` | Completed a bachelor's degree or equivalent. |
| `Master` | Completed a master's degree or equivalent. |
| `Doctorate` | Completed a doctoral degree or equivalent. |
| `Professional` | Completed a professional degree after a bachelor’s degree. |

Education can affect access to jobs, skill development, earnings opportunities, education expenses, and eligibility for public programs. The categories are not necessarily a strictly ordered skill hierarchy; vocational training and academic degrees, for example, are different pathways.

## EmploymentStatus

Represents an individual's relationship with the labor market.

| Value | Description |
|---|---|
| `Employed` | Works for an employer in exchange for compensation. |
| `Unemployed` | Does not currently have a job but is actively seeking work. |
| `SelfEmployed` | Works independently, operates a business, or earns income from contracting. |
| `Retired` | Has withdrawn from regular employment due to retirement. |
| `OutsideLaborForce` | Is neither working nor actively seeking work, for example a full-time student or caregiver. |

A student can also be employed; student status is tracked separately. For the initial model, employment states are mutually exclusive. A more detailed model may distinguish labor-force status from retirement status.

## IndividualExpenses

Records an individual's expenditure and other cash outflows during one simulation month.

| Member | Description |
|---|---|
| `housing` | Rent, property-related recurring costs, and utilities. Mortgage principal and interest are recorded in debt payments instead to avoid counting them twice. |
| `food` | Spending on groceries, meals, and other food purchases. |
| `transportation` | Spending on fuel, public transit, vehicle maintenance, and other transportation services. |
| `healthcare` | Out-of-pocket medical costs, insurance premiums paid by the individual, and other healthcare expenses. |
| `education` | Tuition, educational materials, and training expenses paid by the individual. |
| `discretionary` | Nonessential spending, including entertainment, hobbies, and leisure purchases. |
| `debtPayments` | Payments toward outstanding debt, including both principal repayment and interest. |
| `taxes` | Taxes paid directly by the individual and not already included in another expense category. |

All fields default to zero and should normally be nonnegative. Each payment belongs to exactly one category. Debt principal payments reduce the debt balance; interest payments do not.

### `total()`

Returns the sum of all expenditure categories. Although named expenses, the struct includes debt principal repayment, so its total is a measure of cash outflows rather than economic consumption.

## Income

Records an individual's gross cash inflows during one simulation month, before personal taxes and other expenses.

| Member | Description |
|---|---|
| `wages` | Compensation from employment or labor, before taxes. |
| `investmentIncome` | Cash returns from investments, such as interest and dividends. Unrealized asset appreciation is not included. |
| `governmentTransfers` | Cash payments received from the government, such as unemployment benefits, pensions, or basic income. |
| `other` | Cash income not captured elsewhere, such as net self-employment income or private cash transfers. |

All fields default to zero. Use consistent category definitions to avoid double-counting, particularly for self-employed agents. Borrowed money is not income.

### `total()`

Returns the sum of monthly income categories.

## BehavioralCharacteristics

Represents individual preferences that influence decisions. Two agents with identical income and wealth may behave differently because their behavioral characteristics differ.

| Member | Range | Description |
|---|---|---|
| `propensityToConsume` | [0, 1] | Tendency to spend available disposable income rather than save it. Higher values indicate greater consumption preference. |
| `riskTolerance` | [0, 1] | Willingness to accept uncertainty or potential losses when making financial, business, or career decisions. |
| `mobility` | [0, 1] | Willingness to relocate in response to better employment or economic opportunities. Actual relocation also depends on affordability and other constraints. |

### Interpretation

- **Propensity to consume:** 0 represents a preference to retain available income; 1 represents a preference to spend it. A simple implementation can apply this parameter to income remaining after taxes, required debt payments, and essential expenses when determining discretionary spending.
- **Risk tolerance:** 0 represents strong risk aversion; 1 represents high willingness to take risks. It is a behavioral input, not a probability of success.
- **Mobility:** 0 represents strong reluctance to relocate; 1 represents high willingness to relocate when an opportunity arises.

These preferences can initially remain fixed for each person. Later, they may evolve in response to economic circumstances and life events.

**Implementation note:** The supplied struct does not initialize these three fields. Explicitly initialize them during population generation or supply defaults (for example, 0.8, 0.5, and 0.5 respectively). Such defaults are illustrative assumptions, not population estimates.

## Person

### Identity

| Member | Type | Description |
|---|---|---|
| `id` | `int` | Unique, stable identifier for the person within the simulation. Similar in purpose to a social security number, but generated entirely within the model and not a real identifier. Defaults to -1 until assigned. |

### Financial state

| Member | Type | Description |
|---|---|---|
| `assets` | `double` | Monetary value of non-cash assets owned by the individual, such as real estate, stocks, and business ownership. Excludes savings and is measured before subtracting liabilities. |
| `savings` | `double` | Liquid cash balances available for spending, saving, or emergencies. Includes accessible deposits and excludes assets already counted elsewhere. |
| `debt` | `double` | Outstanding liabilities owed by the individual, such as mortgages, student loans, and credit balances. |
| `monthlyIncome` | `Income` | Breakdown of gross cash income received in the current simulation month. |
| `monthlyExpenses` | `IndividualExpenses` | Breakdown of cash outflows during the current simulation month. |

Balances start at zero and are populated at initialization. In a simple model, savings, assets, and debt are nonnegative. An individual who cannot cover expenses may reduce savings, sell assets, borrow, or leave an obligation unpaid, depending on the rules of the simulation.

### Personal characteristics

| Member | Type / range | Description |
|---|---|---|
| `age` | `int`, ≥ 0 | Age in completed years. Defaults to 18. Influences education, labor-force participation, and health. Retain age in months or a birth month elsewhere if individual birthdays are needed. |
| `education` | `EducationLevel` | Highest completed educational qualification. Defaults to None. |
| `pursuingEducation` | `EducationLevel` | Current program or None. |
| `monthsInProgram` | `int` | Completed months in the current program. |
| `isStudent` | `bool` | Indicates whether the individual is currently enrolled in an educational or training program. Defaults to false. |
| `yearsOfExperience` | `double`, ≥ 0 | Accumulated work experience in years. Can increase by 1/12 for each full-time month worked, or proportionately for part-time work if desired. |
| `behavioralCharacteristics` | `BehavioralCharacteristics` | Individual preferences that influence consumption, risk-taking, and relocation decisions. |
| `skill` | `double`, [0, 1] | Abstract measure of economically productive ability, influenced by education, work experience, training, and skill deterioration. Affects job matching, potential wages, and productivity. |
| `health` | `double`, [0, 1] | Abstract measure of physical health and functional ability. Higher values represent better modeled health. It may change with aging, healthcare access, living conditions, and illness. |
| `wellbeing` | `double`, [0, 1] | Derived indicator of quality of life, influenced by financial security, health, leisure, and social conditions. Higher values represent better modeled circumstances. It should be recalculated using a documented wellbeing model. |

Skill, health, and wellbeing are distinct. A highly skilled person can be unemployed, a healthy person can experience financial insecurity, and a wealthy person can have low wellbeing. These variables should not be interpreted as measures of a person's inherent worth.

#### Wellbeing as a derived metric

An initial prototype could calculate wellbeing as a weighted combination of normalized indicators:

```text
wellbeing = 0.35 * financialSecurity
          + 0.30 * health
          + 0.20 * leisure
          + 0.15 * socialStability
```

Financial security, leisure, and social stability require separate definitions before implementing this formula. They are not currently stored as members. The weights above are illustrative, not empirically validated. Report individual indicators alongside the composite score and perform sensitivity tests on the weights before interpreting policy comparisons.

### Employment

| Member | Type | Description |
|---|---|---|
| `employmentStatus` | `EmploymentStatus` | Current labor-market classification. Defaults to OutsideLaborForce. |
| `employerId` | `int` | Identifier of the business or organization employing this person. Defaults to -1 when there is no assigned employer. Self-employed agents may work without an external employer. |
| `hourlyWage` | `double` | Gross hourly pay rate for wage employment. Defaults to zero. |
| `weeklyWorkHours` | `double` | Number of hours normally worked per week. Defaults to zero. Can represent wage employment or self-employment. |

For a wage-employed agent with regular hours, an approximate monthly wage is:

```cpp
monthlyIncome.wages = hourlyWage * weeklyWorkHours * (52.0 / 12.0);
```

The conversion uses an average of 52 weeks per year. Self-employed income may require a separate rule.

### Member functions

#### `netWorth()`

Calculates the individual's financial net worth:

```cpp
return assets + savings - debt;
```

Net worth can be negative when liabilities exceed owned assets and liquid savings. It excludes future anticipated earnings.

#### `cashFlow()`

Calculates the monthly net cash flow:

```cpp
return monthlyIncome.total() - monthlyExpenses.total();
```

Positive cash flow leaves funds available for saving or other uses. Negative cash flow represents a financing shortfall. The result does not include borrowing, asset purchases, or asset sales unless those transactions are explicitly tracked in a separate accounting system.

#### `isEmployed()`

Returns true if the agent is employed or self-employed, and false otherwise.

```cpp
return employmentStatus == EmploymentStatus::Employed
    || employmentStatus == EmploymentStatus::SelfEmployed;
```

Employment status is the authoritative source for this check. The employer ID alone cannot distinguish self-employment from unemployment.

## Simulation usage

A basic monthly update can follow this sequence:

1. Update employment and labor income.
2. Calculate investment income and applicable government transfers.
3. Calculate taxes and required expenses.
4. Determine discretionary spending from available resources and behavioral preferences.
5. Apply cash flows to financial balances, recording lending, asset sales, and repayments separately as needed.
6. Update education, experience, health, and other evolving characteristics.
7. Recalculate wellbeing.
8. Collect population-level statistics.

### Example policy connections

| Policy | Relevant agent attributes |
|---|---|
| Income taxation | Income, taxes, savings, employment behavior |
| Universal basic income | Government transfers, consumption preferences, savings, wellbeing |
| Minimum wage | Hourly wage, work hours, employment status |
| Education subsidies | Education level, student status, education expenses, skill |
| Healthcare subsidies | Healthcare expenses, health, wellbeing |
| Student debt relief | Debt, debt payments, savings; student-specific debt must be tracked separately for targeted relief. |

## Model boundaries

This specification describes the initial agent data model, not a complete economic model. Actual policy effects require explicit rules for markets, government budgets, household interactions, behavior, and uncertainty. Before drawing real-world conclusions, validate the model against relevant data, test accounting consistency, and evaluate results across multiple assumptions and random seeds.

## Starting savings and unsecured debt

The defaults in `PopulationConfig` use [U.S. Census Bureau, Wealth of Households: 2023, Table 2](https://www2.census.gov/library/publications/2025/demo/p70br-211.pdf#page=5). Amounts are in 2023 U.S. dollars.

| Initial balance | Household measure | Held during 2023 | Year-end median among holders | Synthetic log standard deviation |
|---|---|---:|---:|---:|
| `savings` | Assets at financial institutions | 96.0% | $10,080 | 1.5 |
| `debt` | All unsecured debts | 55.4% | $10,000 | 1.2 |

Each simulated adult (18+) receives independent draws using household benchmarks. This is a development proxy. Aggregating these balances across individuals can overstate totals in multi-person households. Minors start with zero balances. Adult balances are independent of age, income and household composition.

The generator treats financial institution balances as accessible cash and initializes no other assets. It excludes mortgages and auto loans along with the corresponding houses and vehicles. Starting debt is a single unsecured balance. No interest or repayment schedule is inferred.

Census includes some holders with zero year-end balances. The model simplifies this by assigning zero to nonholders and a positive log-normal draw to every holder. The distribution shape, independence, spreads and use of holder medians as positive-balance medians are synthetic assumptions. A zero spread gives every holder the configured median.

Pass a `PopulationConfig` as the third argument to `Simulation::initializePopulation` to override defaults. The same seed reproduces draws on the same toolchain.

## Starting demographics and jobs

These defaults preserve the existing population configuration. Treat the demographic and labor inputs as provisional US benchmarks pending verification of their source years and populations. The sampling rules below are synthetic.

- Age is uniform within a sampled decade. The final band spans 80 through `maxAge` (100 by default). This cap applies only at initialization.
- Education uses the configured eight weights for ages 25+. The lowest group maps to Primary, some college maps to Vocational as a proxy, and professional degrees are grouped with doctorates. For younger adults the draw is capped at the highest allowed category. Minimum ages in configuration order are 11, 15, 18, 19, 20, 22, 24 and 25. Below 11 the category is None. Ages 5–17 start as students with progress assigned by age. Adults begin out of school.
- Everyone under 16 starts outside the labor force. From age 16 onward, 61.8% participate in expectation and 4% of participants are unemployed. Older adults use the same rates. Retirement and self-employment are not separately sampled.
- Employees draw 20 hours per week with probability 16.9%, otherwise 40. Hourly wages are independently log-normal with median $24.51 and log standard deviation 0.56. Education effects are neutral by default. Other agents have zero wages and hours. The first monthly step records earnings.

## School and labor force transitions

Children enroll at 5, finish primary school at 11 and start high school at 14. High school students retain SomeHighSchool if they leave without a diploma. Schooling and employment are independent. A student can earn wages throughout a program.

Pass an `EducationConfig` as the fifth argument to `Simulation::initializePopulation`. The synthetic defaults are:

| Program | Months | Monthly dropout probability | Monthly tuition | Next program after completion |
|---|---:|---:|---:|---|
| High school | 48 | 0.2% | $0 | 10% vocational, 20% associate, 35% bachelor |
| Vocational | 18 | 1% | $300 | None |
| Associate | 24 | 1% | $350 | None |
| Bachelor | 48 | 0.7% | $800 | 20% master, 5% professional |
| Master | 24 | 0.5% | $1,000 | 10% doctorate |
| Doctorate | 60 | 0.5% | $500 | None |
| Professional | 36 | 0.5% | $1,800 | None |

Students pay tuition through ordinary consumption, plus any adult student costs. Unfunded expenses increase general debt. At month end, dropout is checked before graduation. Dropping out preserves the previous qualification. After graduation the remaining probability means leaving education. The next program starts billing the following month. There is no later re-enrollment or financial aid decision.

To model degree effects, set multipliers such as `jobs.educationEffects[EducationLevel::Bachelor] = {1.2, 1.1, 0.9};` for starting wages, job finding and job loss respectively. Only completed qualifications count. A degree does not change pay at an existing job.

From age 16, people outside the labor force can start searching. Job seekers can stop searching and employees can leave work voluntarily. These participation changes precede hiring and layoffs. Each person can make one employment transition per month.

At the start of each month, retirement takes priority for employed and self-employed people with zero debt and positive savings covering at least `EmploymentConfig::retirementSavingsYears` years of housing, food, transportation and healthcare. The synthetic default is 25 years ($690,000 at middle-income costs). Set the years to zero to disable retirement. Age plays no role. Retirees are counted in both `retired` and the broader `outside_labor_force` CSV column for ages 16 and up. They remain retired even after exhausting savings. Ordinary consumption and borrowing rules apply. There is no pension or automatic return to work.

## Income brackets and living standards

At initialization and after each monthly employment update, rank employees with positive gross monthly wages into thirds. Equal wages share the midpoint rank of their group, so groups can have different sizes. A lone earner ranks in the middle. People without wages use the low bracket and do not affect the cutoffs. Transfers and savings do not count as earnings.

Each person starts with a `livingStandard` matching their `incomeBracket`. Retirement uses the opening living standard. Before spending, the standard moves one step after three consecutive months of pressure in the same direction. Matching income resets the counter and reversing direction starts a new count. Configure the interval with `LivingCosts::monthsPerLivingStandardChange`. A high earner who loses all wages pays high costs for two months, middle costs in months three through five and low costs from month six.

## Monthly consumption

Pass a `LivingCosts` value to the Simulation constructor to change these synthetic monthly amounts per adult. Each person’s `livingStandard` selects spending and retirement costs. Low, middle and high brackets cost $1,150, $2,300 and $4,800 per month respectively. Adult student costs are separate and default to $0. Minors have no modeled essential expenses until they turn 18. Household support and dependent costs are omitted.

After taxes and essential expenses, borrowers use a fraction of positive monthly surplus to repay principal (40% by default), capped at the outstanding balance. They apply their propensity to consume to the remaining surplus and save the rest. Shortfalls use savings first, then unlimited unsecured borrowing. No interest or credit limits apply. Monthly changes in personal debt equal new loans minus principal repayments.

The latest month's `Simulation::monthlyFlows()` groups employers, sellers and lenders into one external sector. Taxes and transfers move cash between people and government. Only wages, investment income and other private income count as external income. External lenders fund personal borrowing and any government deficit remaining after drawing down the treasury. Flows reset each month and on population initialization.

Each month, the change in personal savings plus the change in treasury cash plus the external cash change should equal zero, within rounding error.

## Financial shocks

Pass a `FinancialShockConfig` as the sixth argument to `Simulation::initializePopulation`. Each adult faces independent monthly chances of medical expenses (1%, $2,000 median), repairs (2%, $1,000 median) and other expenses (1%, $500 median). These synthetic defaults use log-normal costs with a log standard deviation of 0.5. Set `costLogStdDev` to zero for fixed costs or use `FinancialShockConfig{0, 0, 0}` to disable all shocks. Each occurrence and severity uses a [separate keyed draw](experiments.md#matched-random-events).

Each month's events add to `monthlyExpenses.unexpected` before debt repayment and discretionary spending. Savings and then new borrowing cover shortfalls. The CSV column `unexpected_expenses` is already included in `total_consumption`.

## Monthly statistics

`StatisticsSystem::collect` reads the population after monthly settlement. Each CSV row represents one completed simulation month. Counts refer to people. Monetary flows are dollars per month and balances are dollars at month end. Rates are fractions (0.05 means 5%). A zero denominator yields zero.

- Employment includes self-employment. Unemployment divides job seekers by employed people plus job seekers. Participation divides that labor force by everyone aged 16 or older, including retirees. Students can also work.
- Income includes transfers before taxes. Disposable income is total income less personal taxes. Income, savings, debt and net worth distributions cover all people, including children and zero balances. Net worth includes assets and savings less debt. The share in debt counts people with positive outstanding balances divided by population.
- The income Gini uses the population formula for nonnegative gross incomes. Equal or all-zero incomes give zero. Larger values indicate more inequality.
- The savings rate is disposable income less consumption, divided by disposable income. It can be negative. Repaying principal reduces liabilities and is excluded from consumption.
- Budget balance is monthly government revenue less expenditure. Negative values indicate a deficit. Unemployment and UBI payments are components of government expenditure.

### Wealth and affordability

The dashboard’s Wealth view compares these monthly indicators alongside the all-ages median.

- `adult_median_net_worth` is the median of assets plus savings minus debt among people aged 18 or older at month end.
- `share_negative_net_worth` counts people of all ages whose net worth is strictly below zero, divided by the whole population. A person can have debt and still have positive net worth.
- `adult_essentials_shortfall_rate` counts adults whose monthly income including transfers, less taxes, falls below their recorded housing, food, transportation and healthcare expenses. The denominator is adults aged 18 or older at month end. Someone who turns 18 at month end starts paying adult costs the following month. The comparison excludes tuition, shocks, discretionary purchases and debt payments. Savings or borrowing may still cover the gap.

Both adult indicators report zero when there are no adults.
