# How a payment is saved

## Trace one payment in the debugger

1. Start the application with `--demo`. Open Record payment and enter 12.34.
   The button stays disabled until you choose a resident.
2. In [forms.cpp](../forms.cpp), set a breakpoint in `showPayment` at `update`.
   Index -1 means no selection. Qt emits `currentIndexChanged` or `valueChanged`
   when an input changes.
3. Choose a resident. The combo box stores the database ID as item data.
   The form reads `currentData()` because sorting can change a display index.
   The payment amount is converted to 1234 cents before calling the service.
4. In [payments.cpp](../payments.cpp), step through `recordPayment`.
   The insert returns a payment ID. The next insert saves method, purpose
   and billing month as revision zero. Both writes commit together.
5. In [schema.sql](../schema.sql), compare `validate_payments_insert` and
   `validate_payments_update`. Both require integer cents and a calendar date.
   The foreign key requires an existing resident. SQL errors keep the form open.
6. In [views.cpp](../views.cpp), inspect `reloadAfterSave`. The insert has
   already committed. The retry loop captures the read function and the window.
   It has no reference to the operation that saved the payment. Payments now
   displays the resident ID separately from the payment ID.

## Trace a correction

1. Record EUR 3500 for Rent. Select that payment and click View payment.
2. Set a breakpoint inside `correctPayment` in [payments.cpp](../payments.cpp).
   Enter EUR 350 and the reason Extra zero. Click Save correction.
3. Inspect `original.details.cents` (350000) and `data.cents` (35000).
   The service acquires a write lock, reads the latest snapshot again and
   rejects a stale or unchanged edit. It appends revision 1 with the full
   corrected amount and a UTC timestamp. The original amount is preserved.
4. Open the payment again. Both entries appear in the history. Check the
   resident profile and monthly report. The SQL view `current_payments`
   selects the highest revision per payment, so the count stays unchanged.

The optional billing month describes what the payment covers. Reports group
receipts by their local payment date. Corrections can change historical
totals. File mode records the signed-in operator in the activity log.
The application cannot prevent direct file edits. Refunds and reassignment
to another resident are outside the correction workflow.

## Schema upgrades

The application enables foreign keys before opening a transaction. Version 0
receives the original schema and validation triggers. The version 1 to 2 step
adds resident_contacts, with at most one row per resident. No contact data
is required. Version 3 adds [room settings and availability rules](ROOMS.md).
Version 4 adds [payment versions](../payments-v4.sql). Older payments have
no revision-zero row. Their original amount remains visible with unspecified
method and purpose until corrected.
Version 5 adds [rent rate history](RENT.md) without assigning prices to existing records.
Version 6 adds [assignments and activity history](ACTIVITY.md).
Version 7 adds [receipt date history](DATES.md).
Version 8 adds [reversible archiving](ARCHIVE.md).
The changes and user_version commit together. Unsupported
versions fail at startup. Close older application instances before upgrading.

The new triggers also guard bed counts, stay dates and incident dates.
They validate new inserts and updates to relevant columns. They do not repair
existing records or detect overlapping historical stays. The transaction
does not replace a verified backup. No automatic backup is created.

## Regression tests

Read [tests.cpp](../tests.cpp) in this order.

- `dashboardWorkflow` checks explicit choices and cancellation.
- `paymentReloadFailure` removes a view in the test database, records one
  payment, restores the view and clicks Retry. Both the database count and
  refreshed table must reflect exactly one addition.
- `databaseValidation` bypasses widgets to exercise SQLite directly.
- `schemaVersion` verifies that a newer database is left untouched.
- `fileUpgrade` uses a temporary file with a deliberately incompatible table.
  It checks rollback, recovery, reopening and preservation of an existing room.
- `paymentCorrections` checks rollback, stale edits, history and report totals.
- `correctionWindow` checks the reason field and refreshed amount.

A repeated manual submission is still a separate payment. Editable records
use [optimistic concurrency control](CONCURRENCY.md).
