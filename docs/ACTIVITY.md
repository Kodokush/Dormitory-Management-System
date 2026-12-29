# Responsible staff and activity history

## Walkthrough

1. Start the demo. Check Lea Sommer into A-101 and select Eva Becker under
   Responsible staff. Open Stays to see the assignment.
2. Switch role to Accountant. Record a payment and choose an employee.
   Correct the amount and enter a reason.
3. Switch back to Administrator. Open Activity log and search for Accountant.
   The payment and correction have separate events. The demo uses Demo as
   the operator and captures the active role. File mode uses the signed-in
   username. Timestamps are UTC.
4. Open Payments to inspect the corrected record and its original assignment.
   The reason is available in payment history.

![Administrator activity history](audit.png)

## Data model

[Schema version 6](../audit-v6.sql) adds two tables. An assignment refers to
exactly one stay or payment. A unique constraint prevents duplicate joins.
The employee ID points to the staff directory. No selection means no row.
Older data stays unassigned. The lists show the current directory name.
The activity log stores the name and ID as they were at the time of the
event. Renaming a staff member does not rewrite the log.

[Audit::append](../audit.cpp) takes the operator and role from the active
session. Only administrators can query the log through the application.
The search matches text across all columns. It runs locally on the full
log, which is intended for small datasets.

## What is recorded

- Archiving and restoring rooms, residents and employees.
- Room and resident creation and edits, including profile and room settings.
- Staff and incident creation and edits.
- Stay date corrections, check-in, checkout and moves. A move records the old checkout, the new
  check-in and a move summary. Responsible staff refer to the new check-in.
- Payment creation and corrections, with amounts in cents. Corrections
  reference the payment revision and leave the original assignment intact.
- Room and personal rate changes, including switching back to room pricing.
- Successful database restores. The restored log replaces the previous
  timeline before the restore event is appended. See [Backups](BACKUP.md).

There are no events for reads, logins, account administration, exports,
failed operations or direct SQL edits. Reset demo starts a fresh sample log.
This is application history in a writable local SQLite file. It cannot
provide independent evidence of tampering.

## Debugging transaction boundaries

Set breakpoints in [checkIn](../services.cpp), [moveResident](../residentprofile.cpp)
and [Audit::append](../audit.cpp). A standalone check-in uses a SQLite
savepoint. Releasing it commits only if there is no enclosing transaction.
During a move, the outer transaction remains in control until both stays
and all events have been saved. A failed transfer leaves the original stay
and event history intact.

The auditTrail test in [tests.cpp](../tests.cpp) injects a failing SQLite
trigger into the in-memory fixture. It checks rollback for a stay, a new
payment, a correction and a rate change. The backupWorkflow test covers a
version 5 upgrade and a round trip through the recovery snapshot.
