# Monthly accounting audit

Run `ctest --test-dir build -R '^accounting$' --output-on-failure` after building.
The [audit](../tests/accounting.cpp) checks each month of 25-month runs with
seeds 42, 137 and 2026. Two year boundaries exercise age changes and annual
withholding resets. Each run uses 200 people except the single-person case.

The nine cases cover individual and household baselines, combined progressive
tax, payroll, UBI and universal coverage in both models, high UBI with zero
income tax, 100% income tax with high housing costs and guaranteed adult medical
shocks, no starting savings or employment, zero basic costs without shocks,
and a single person. Joint scenarios enable both accounts for eligible homes.
The existing household system test also runs a 120-month conservation check.

## Closing balances

Amounts are dollars. Changes are closing balances minus opening balances.
Monthly flows reset each step. Savings include personal and joint cash once
each. Assets outside these accounts are excluded.

- A person's available cash is opening savings plus external earnings, cash
  benefits and net household transfers, less taxes, private purchases and
  all debt payments. Negative cash becomes a personal loan. Positive cash
  becomes closing savings. Withholding refunds can make taxes negative.
- Net person-to-person support sums to zero in each generated home. Member
  transfers include support, joint withdrawals and loan proceeds less deposits.
  Joint savings change by new joint loans less summed member transfers.
  Joint debt changes by new loans less joint repayments. The current rules
  never originate and repay joint debt in the same month.
- Employer payroll enters revenue directly and is included once in payroll
  revenue. Employee taxes include income tax, employee payroll and the health
  levy. Cash benefits include UBI, unemployment and Social Security. Public
  healthcare goes directly to providers. Patient liability is measured before
  bill sharing. Housing savings relative to separate homes are informational.
- The treasury receives taxes and pays cash benefits and public healthcare.
  Borrowing covers any deficit remaining after using treasury cash. Surpluses
  accumulate in the treasury. There is no public debt repayment or interest.

External counterparties are employers and other income sources, merchants,
healthcare providers and lenders. With private borrowing and repayments
including both personal and joint accounts, the cash identity is

```text
change in savings + change in treasury
  = external earnings + employer payroll + private loans + public loans
    - private purchases - public healthcare - private repayments
```

## Findings and limits

No unreconciled balances appeared in these runs. Comparisons reject nonfinite
values and allow an absolute difference of 0.000001 dollars plus 1e-12 times
the absolute expected value for floating-point accumulation. Failures print
scenario, seed, month, account, entity index where applicable, expected and
actual amounts and their difference.

The model stores net support per member. The audit checks gross support
against net receipts as a lower bound. Exact gross transfers are checked in
small examples in [household tests](../tests/household_system.cpp). The audit
infers personal repayment from the debt change and new borrowing, then checks
the remainder against joint debt. These records cannot independently establish
every payment's recipient. Conservation also cannot establish whether a tax
rule or an economic assumption is realistic.
