# Childcare and dependent expenses

Enable **Model households** and **Model childcare** in a new dashboard
experiment, then open **Childcare**. Both dashboard scenarios use the same
care rules. For an on/off comparison, run `./build/whatif --childcare`.
The default is off. Births and mortality are optional.

## Monthly costs per child

These are synthetic dollar amounts for sensitivity testing. They assume
the same paid care at a given age regardless of adult employment. The
model has no evidence here for changes to parental leave, unpaid care
or working hours, so those behaviors stay unchanged.

| Age | Childcare | School supplies and fees | Other care | Gross total |
|---|---:|---:|---:|---:|
| 0–2 | 1,000 | 0 | 100 | 1,100 |
| 3–4 | 750 | 0 | 75 | 825 |
| 5–12 | 300 | 80 | 50 | 430 |
| 13–17 | 0 | 120 | 40 | 160 |

Other care represents personal care supplies. Charges start in the birth
month, change on birthdays and end at 18. They supplement food, transport
and healthcare. School fees stay separate from tuition. Shared housing,
utilities and other shared bill splits exclude these charges.

## Who pays

For homes with up to $4,000 in combined gross monthly adult income
(including transfers, before taxes and household support), government
pays providers half the childcare column. This illustrative cutoff creates
a sharp eligibility change. Every resident adult counts, including roommates.
Children in public care use the existing public grant for uncovered needs
and receive no separate subsidy.

The child's net bill counts toward household essentials and consumption.
The child's resources and household support cover it, with mandatory parents
or guardians splitting any remaining shortfall. Support is an internal
transfer. The subsidy enters government spending and external receipts
once. Subtract `childcare_subsidy` from the sum of `childcare`,
`school_expenses` and `other_care` to recover net bills before support
and public care grants.

## Matched comparisons

In the test families, a lone earner making $4,000, a couple earning
$4,000 and $0, and a couple earning $2,000 each all face the same
$1,040 additional monthly bill for children aged 0, 5 and 13. Gross costs
are $1,690 and the subsidy is $650. At $4,001 the family pays all $1,690.
A single infant at the eligible income costs $600 after subsidy.

In the 10,000-person CLI comparison (seed 42), month-one gross charges
were $1,044,675 and subsidies were $196,875. The share of households
whose current income fell short of essentials rose from 39.98% to 44.05%.
This measures simulated income shortfalls under these assumptions.
Savings and borrowing can still fund the bills.
