# Release review for 0.9.0-dev

26 December 2026 | Windows | Qt 6.8.3 | SQLite schema 8

## Follow-up

All five numbered findings below describe the pre-fix build. The follow-up
added regression coverage in fileUpgrade, stayDateRules, pdfDestination
and resetRentFilters. The legacy rooms table also omitted the nonblank
room number constraint. The importer accepts both known layouts and checks
the values before replacing data. Account setup now records a pending phase
before committing the first account. See [setup recovery](ACCESS.md) and
[backup compatibility](BACKUP.md) for the current behavior.

RentBalance::balance now supplies paid minus charge across screens.
PDF replacement checks the completed filename and defaults to Cancel.
Demo reset and restore share MainWindow::resetFilters.

## Original assessment

The current demo is suitable for a portfolio walkthrough with fictional data.
Resolve the first two findings before relying on backup portability or first-run
recovery. This review covers the current implementation. The [earlier audit](AUDIT.md)
describes the baseline before the reliability work.

## 1. An upgraded database can produce a backup that a fresh installation rejects

**High priority, reproduced.** The fixture in [fileUpgrade](../tests.cpp#L1072)
uses a valid rooms table with a different spelling of the capacity constraint.
[Initialization](../storage.cpp#L60) retains the existing table. The
[backup verifier](../backup.cpp#L97) compares the full CREATE TABLE strings
from the snapshot and the destination, including whitespace. The legacy table also lacks the nonblank number check.

Reproduction with the compiled core and temporary databases

1. Create the rooms table from fileUpgrade, insert Existing with two beds and
   call initializeSchema. Complete local administrator setup.
2. Run Backup::create. The snapshot passes verification against the source.
3. Initialize an empty database from the current schema, sign in and restore
   the snapshot. Both databases report version 8.
4. Restore reports "Incompatible table: rooms". The destination stays empty.
   The failure occurs before replacing live rows.

Add a cross-database regression test joining fileUpgrade and backupWorkflow.
Define a narrow compatibility policy for known legacy layouts. Normalize
supported tables during migration or import by explicit column names into the
live schema. Keep rejection tests for unknown layouts and invalid data.
Do not simply remove schema checks.

## 2. Initial account setup can partially succeed

**High priority, reproduced with a simulated write failure.**
[Access::setup](../access.cpp#L161) creates the first administrator in
accounts.sqlite before marking the residence database. These are separate
connections. A failure in the second write leaves the account committed.

In a temporary file-backed fixture, open both stores and enable query_only
on the residence connection just for setup. Setup reports a write error.
Restore normal writes and reopen Access. The app now reports that setup is
complete and accepts the original credentials, but application_id is zero.
The missing-account-file check in [Access::open](../access.cpp#L133) depends
on that marker. A normal setup in a separate run produced the expected marker.

Design a recoverable initialization step. Distinguish an interrupted setup
from a new installation, avoid a second administrator and verify both stores
before reporting success. Test restart, retry and missing-file handling.

## 3. The same balance has opposite signs on two screens

**Medium priority, verified in code.** [Stay preview](../staydates.cpp#L39)
subtracts paid from charge. [Rent balances](../rentpage.cpp#L151) subtracts
charge from paid. With EUR 330 due and EUR 295 paid the preview displays
35.00 while the table displays -35.00. Both explanations are present in
[the guide](GUIDE.md). The discrepancy affects interpretation of the amounts.

Use one signed balance in RentBalance and label debt and credit explicitly.
Test both screens for debt, credit, zero and missing rates. Keep the dashboard
outstanding total as a positive amount owed.

## 4. PDF export can change the destination after the file dialog

**Medium priority, static finding.** [Export PDF](../printing.cpp#L181)
appends .pdf after the dialog returns. If the dialog returns a different
suffix, its overwrite prompt may concern a different file. QSaveFile protects
against partial writes but can replace an existing file on commit.

Check the final path before replacing an existing file. Test an existing
report.txt.pdf when the dialog returns report.txt, including cancellation.
This scenario was not exercised with a native file dialog.

## 5. Reset demo leaves the rent filter in place

**Low priority, static finding.** [Reset demo](../views.cpp#L523) resets
the six table pages and general search. RentPage stores its own month and
exact filter. The [restore path](../views.cpp#L632) also resets those.
Use a shared reset routine and test with a prior month and a filtered ID.

## Engineering and release checks

- Keep the separation between the core and UI targets, integer cents,
  transaction rollback tests and service-level role checks.
- [MainWindow](../views.cpp#L143) assembles navigation, editors, archive
  actions and reports in one constructor. Extract action groups when changing
  those workflows. Keep QObject ownership explicit. No lifetime failure was
  reproduced. No memory sanitizer was run.
- [TablePage](../tablepage.cpp) loads all records. This suits the documented
  small local dataset. Measure search latency before adding pagination.
- Split [tests.cpp](../tests.cpp) by workflow and isolate file-backed fixtures.
  Add explicit version 6 and 7 restore cases alongside the older snapshots.
- The [CI workflow](../.github/workflows/build.yml) targets Linux. Add a
  Windows build and a packaged launch check before publishing a Windows build.

## Verification boundary

The existing Windows Release test executable reported 55 passes including
suite setup and cleanup, zero failures and zero skips using the offscreen
plugin. The plugin logged font and layout warnings. The two reproductions
above used separate temporary probes linked to the existing core library.
They are outside the automated suite. This review did not run Linux CI,
verify a clean installation, test native printer dialogs or change application
behavior. No live residence data was used.
