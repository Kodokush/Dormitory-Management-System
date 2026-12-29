# Correcting dates

## Try a stay correction

1. Start the demo as Administrator and open Stays. Choose All stays and
   select Noah Bell's completed stay. Click Correct dates.
2. Move check-in forward one day and click Preview. The first month has
   one fewer night. A positive balance indicates credit. Missing rate means
   that no reliable balance is available for that month.
3. Edit either date. Save dates becomes unavailable until the next preview.
   Save and inspect the old and new dates in Activity log.

![Stay date preview](dates.png)

## How the calculation works

[staydates.cpp](../staydates.cpp) treats check-in as inclusive and checkout
as exclusive. A same-day stay consumes zero nights. A resident may change rooms
on checkout day. An active stay stays active. Checkout remains a separate action.
Future dates and overlaps for the same resident are rejected.

Room capacity is checked on the first night and every other arrival in the
interval. Occupancy can only increase at those boundaries. The application
has no historical capacity or maintenance calendar and uses current capacity.

Set a breakpoint at applyDates. Preview runs the same UPDATE and
[rent calculation](../rent.cpp) as Save, then rolls back to a savepoint.
No transaction remains open while the administrator reviews the balances.
Save checks the original stay, reruns the checks and compares the preview
under a write lock. The date update and activity entry commit together.
Each preview covers at most 120 calendar months and runs on the UI thread.

## Correct a receipt

In Payments, open View payment, change Payment date, enter a reason and save.
Check the payment report for both months. A payment received in March for
February still counts towards February rent if Billing month stays unchanged.

[Schema version 7](../dates-v7.sql) stores the effective receipt date for
each new correction using the payment ID and revision as a composite key.
Older revisions use the original date. The current_payments view reads only
the latest revision. [payments.cpp](../payments.cpp) preserves the corrected
date when a later correction changes just the amount.

See paymentDates, stayDateRules, stayDateDialog and backupWorkflow in
[tests.cpp](../tests.cpp).
