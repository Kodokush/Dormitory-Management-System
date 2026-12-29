# Dashboard calculations

[loadDashboard](../dashboarddata.cpp) gathers the data before
[Dashboard::refresh](../dashboard.cpp) updates the widgets. The screen
refreshes after a successful write and on return to Dashboard. There is
no background polling of other application instances.

## Reading the numbers

- Receipts use the local payment date and the latest corrected amount.
  [paymentReport](../reports.cpp) groups all purposes, including deposits.
  A six-element array starts at zero. Each result is placed at the month
  offset from the first displayed month, including across a year boundary.
  Missing months stay in their original positions. The dark bar marks the
  current month through today. The chart tooltip lists exact EUR amounts.
- Rent due uses [rentBalances](../rent.cpp) for the current billing month.
  It includes projected nights through month end for open stays. Only
  positive shortfalls count. An overpayment cannot cancel someone else's
  debt. Missing rates or overlapping stays are marked for review and
  excluded from the total. This figure is not a cumulative overdue balance.
- Maintenance counts rooms marked Maintenance. Out of service rooms are
  shown separately. Both modes are excluded from the bed occupancy denominator.
- Unresolved incidents include Open and In review. Resolved incidents still
  appear in the full incident list.

## Try it in Visual Studio

1. Start with `--demo`. Set a breakpoint in `loadDashboard` on the line
   that increments `data.debtors`. Inspect the charge and payment in cents.
2. Open Payments from the receipts card. Record EUR 35 for Sam Rivera as
   Rent with the current billing month. Return to Dashboard. Receipts rise
   to EUR 1060.50 and the outstanding total falls to zero.
3. Reset the demo and repeat with Deposit. Receipts again rise to EUR 1060.50
   while Sam still owes EUR 35.00.
4. Open Rooms from the maintenance card. Mark B-202 as Maintenance.
   The occupancy indicator changes from 38% to 50% with three occupied beds.

In [tests.cpp](../tests.cpp), dashboardMetrics checks the month boundary,
corrections, deposits, missing rates and maintenance. dashboardNavigation
checks all four destinations, billing month selection and rate changes.
The demo uses five historical rent payments for Noah Bell's completed stay.
These records exist only in the in-memory demo database.
