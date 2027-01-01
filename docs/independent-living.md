# Independent living

Enable **Model independent living** in the dashboard or run
`./build/whatif --independent-living` to compare the same starting population
with and without independent living. The feature requires households and is off
by default. The output columns `departures` and `returns_home` count completed
moves in the month the new household starts paying bills.

## Leaving a parent's home

An adult living with a known parent can move into a new single-person household.
The model keeps partners and dependent children with their resident partners,
parents and guardians. Reaching 18 changes eligibility. Students continue their
program and workers keep their employment through a move.

The budget uses a three-month average of wages, investment income and government
benefits after tax. Living alone must be affordable at the person's current living
standard, including routine out-of-pocket healthcare and tuition. Existing debt
repayment in this model comes from surplus income. Withdrawals, windfalls, loans
and joint accounts cannot fund a recurring gap. Moves have no one-time fee.

Parents can fund an adult child's shortfall from recurring surplus after their
own necessary bills and existing support obligations. The configured
`maxSupportFraction` caps that contribution. Each parent's offers are proportional
to their adult children's uncovered costs, including children who live away.
Contributions from multiple parents are capped at the child's remaining need.
For example, one parent with $300 available and children short $400 and $200
contributes $200 and $100. Tuition assigned to a parent on a shared bill is
already paid. Once the student lives away, tuition enters their own budget.
Support is reassessed monthly and can continue after graduation.

The departure forecast reprices the remaining home's bills and reserves support
already committed to siblings. Eligible adults are considered in person-ID order.
The default monthly departure probability is 2%, multiplied by 0.5 while enrolled.
Both are synthetic parameters. A successful draw schedules the move for the next
month, after deaths and births and before bills. A move requires a qualifying
home and family situation at that point.

## Returning home

After moving out, three consecutive months in which current income and support
fall short of necessary costs allow a return. A covered month resets the count.
Each qualifying month carries a 50% chance of returning. With multiple living
parents at different addresses, the parent with the lowest person ID is selected.
The CLI accepts `--move-out-probability`, `--student-multiplier` and
`--return-probability` as fractions between zero and one.

Personal assets, savings and debt follow the person. Joint accounts stay with
their original home. The new single-person home starts without joint accounts
and is retired if a return leaves it empty. Existing bills drop the departing
resident. Fixed totals are retained and usage-based bills are repriced. A
returning adult rejoins whole-home bills. For custom splits their starting
weight is the mean positive adult weight. If a designated provider leaves,
the highest-income adult participant takes over, with ties settled by person ID.

Family links continue across addresses, including sibling support and inheritance
under the existing heir priority. Each person's historical parent IDs remain
available through the simulation API after either generation dies.
