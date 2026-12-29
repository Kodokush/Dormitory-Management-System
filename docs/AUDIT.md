# Engineering review | 24 December 2026

This review records the baseline before the first reliability changes.
See [write path and validation](WRITE_PATH.md) for the initial fixes. Later changes added [backup and recovery](BACKUP.md)
and [concurrent edit checks](CONCURRENCY.md).

**Release decision.** Suitable for a supervised demonstration with fictional data.
Before distributing a build, address the write-path issues below and test an upgrade
on a disposable copy. The current build cannot support an auditable payment ledger.

## Evidence and limits

- Read the revised VCL source, DFM bindings and project files. The Access file,
  compiled help and a runnable legacy build were unavailable in the source tree.
  Database constraints in Access remain unknown. Legacy conclusions are static.
- Re-ran the existing Windows Release Qt Test executable. All 16 test functions
  passed, plus suite initialization and cleanup. No new build was needed for
  this documentation review. The suite uses a shared in-memory connection.
- Executed the current schema independently with Python SQLite 3.53.4 in memory
  and replayed the update and report queries on two temporary file connections.
  These SQL probes bypass the widgets and services. The Qt driver can use a
  different SQLite version. No user database was opened.
- No Linux runner, physical printer, installer or full production dataset was tested.
  The findings below are a point-in-time review, not a proof of completeness.

## First fixes in the Qt application

### 1. Implicit choices can write to the wrong record | High, UI

In forms.cpp, populate selects the first item implicitly. Check-in and checkout
accept that selection immediately. Payment only requires a positive amount.
The dashboardWorkflow test confirms check-in and payment without selecting
a person. A search or highlighted row on the underlying screen does not constrain
these lists. Checkout can end a stay the operator never chose.

Start each required choice at index -1. Enable submit only after explicit selection.
Show the resident ID, room and arrival date on checkout. Test that opening a form
and pressing Enter does nothing until the required choices are made.

### 2. A successful write can look like a failed write | High, code path

In views.cpp, the action handler runs the write and refresh in one try block.
A read failure after an auto-committed payment leads to 'Cannot complete action'.
Retrying can create a second payment. The same ambiguity affects staff and
incident edits. This is a failure path identified by inspection.

Separate save from reload. On a reload failure, show 'Saved. Refresh failed.'
and retry only the read. Inject a failing reload and assert one payment row.
Use an operation identifier for safe retries. Two genuine payments can have
the same amount, resident and date, so those fields cannot be a unique key.

### 3. Money and capacity constraints admit invalid types | High, direct SQL

schema.sql uses integer affinity and positivity checks. The following independent
probe runs against a fresh schema in memory. It deliberately inserts invalid data.

```sql
INSERT INTO residents(name) VALUES ('A'), ('B');
INSERT INTO rooms(number,capacity) VALUES ('R',1.5);
INSERT INTO stays(resident,room) VALUES (1,1),(2,1);
SELECT free FROM availability;
INSERT INTO payments(resident,cents,paid)
VALUES (1,12.5,'2026-02-30'),(2,'oops','bad');
SELECT typeof(cents),paid FROM payments;
PRAGMA integrity_check;
PRAGMA foreign_key_check;
```

Observed free = -0.5, payment storage classes real and text, integrity_check
returned ok and foreign_key_check returned no rows. A valid one-bed room did
reject a second occupant and a second active stay for one resident was rejected.
The widget uses integer beds and the payment service takes integer cents.

Use explicit integer storage checks or compatible STRICT tables. Validate existing
rows before migration. Never silently round existing amounts. Test the same cases
through QSQLITE, including updates, and keep the active-stay tests.

### 4. No versioned upgrade or recovery path | High for existing files

storage.cpp initializes statements individually with CREATE IF NOT EXISTS.
PRAGMA user_version returned 0. Changing a trigger or CHECK in the source
does not replace an existing definition. An error can leave earlier statements
committed. upgradeStaff drops tables in the current schema and recreates them.
It does not exercise a prior on-disk release, reopen, rollback or recovery.

Enable foreign keys before starting a transaction. Add sequential migrations,
a verified backup and a fixture from each supported version. Test interruption
halfway through migration, reopening and refusal of newer unknown versions.
Keep the existing transaction and in-memory reset guard for demo data.

### 5. Historical identity and corrections | High for accounting

Payments, stays and incidents display current names via joins. The payment ID
is visible, but the resident ID is absent from the payment table and PDF.
Two synthetic residents called Alex produced identical name/date/amount cells.
After renaming one resident the old report changed. Foreign keys stayed correct.
Changing a room number or staff name has similar consequences.

Display stable reference IDs on linked records. Decide whether reports show
current labels or historical snapshots. Add reversal entries with reasons for
payment corrections and an explicit checkout correction flow. Prevent silent
overwrites of incident status if history is required. No in-app reversal,
staff archive or change log exists today.

### 6. Concurrent edits can overwrite each other | Medium, two connections

Two connections read a resident. A changed the name to Alex Green. B then
saved Alex Blue using the original ID. The second update succeeded with no
warning. services.cpp checks the affected row count but compares only the ID.
The dashboard and open forms can also be stale after another instance writes.

Choose single-instance operation or add revision checks and a reload path.
Test two editors changing the same record and two attempts at the last bed.

## Other Qt findings

| Area and evidence | Consequence and proposed check |
| --- | --- |
| Dates in schema.sql | Arrival 'x' and departure 'z', overlapping completed stays and a 2099 incident passed direct SQL. The incident service rejects future dates. Define same-day boundaries, validate ISO dates and test historical overlap before importing data. |
| Financial model | Payments lack a billing period, payment method, staff reference, receipt and correction link. Totals measure cash received. They cannot establish debt, rent due or who processed the payment. |
| Payment presentation | The dashboard now uses integer cents for receipts and outstanding rent. Review the remaining SQL display conversions and test large amounts and German decimal input. |
| Input rules | The room editor caps new rooms at 100 beds and the payment widget caps amounts at EUR 1,000,000. Services do not enforce both limits. Document intentional UI limits or centralize domain limits. |
| Incident workflow | Status and category lists are duplicated in forms.cpp and schema.sql. All status changes are allowed. The editor overwrites previous values. Define allowed transitions only if required. |
| Search and sorting | The proxy matches any visible substring. ID 1 can match 10 and dates. Only Staff enables header sorting. Active-only stays need a dedicated predicate. Use typed filters and numeric sorting for money. |
| Scale | Every write reloads the dashboard and six complete models on the GUI thread. Incident rows also relayout on resize. The monthly query plan showed SCAN payments and a temporary grouping tree. Benchmark a larger fixture, then evaluate an index on paid, paging and targeted refresh. |
| UI structure | setupWindow combines SQL, navigation, editing and error handling. Parallel page names, enum values, widget order and empty-state arrays have to match. Extract page definitions and view models. |
| Error handling | Services match driver text and throw QString. Some database errors reach users verbatim. Several query loops do not check lastError after iteration. Distinguish invalid input, busy storage and incomplete reads. |
| PDF and printing | printing.cpp ignores the preview render return value. The renderer uses fixed header widths and line heights. A manually appended .pdf suffix can change the destination after the file dialog. Check the final destination before replacing an existing file. Test narrow printer layouts and long multilingual names. |
| Export scope | The table PDF follows search. Monthly reports always include all residents. Filtered PDFs say Filtered results without identifying the criteria. Make scope explicit before export. |
| Data handling | Local files and exports contain names, contacts and allegations. There is no application authentication, encryption, retention policy or role enforcement. Staff job titles grant no permissions. Keep the demo fictional. |
| Test maintenance | tests.cpp relies on numeric page indices, first child matches, button captions and timed modal callbacks. Some assertions inside callbacks can leave a dialog open until timeout. Use object names and guaranteed cleanup. The PDF test checks byte markers, not readable content. |
| Release | The app directory had 29 files before this review and no Git metadata. The ignore list omits CSV, PDF, generic database and log exports. No license or Windows CI job was present. Check distribution rights and Qt runtime notices before shipping binaries. Test a clean Windows install without the development PATH. |

## Legacy review and migration gaps

Line references use the revised source copy. These observations distinguish
old implementation defects from product decisions in the rewrite.

| Legacy evidence | Finding or change |
| --- | --- |
| CWork.cpp 20-40 | Startup requires Coursework.accdb beside the executable and ACE 16.0. Two error strings contain literal question marks. Opening six tables is outside the connection catch block. |
| CWork.cpp 332-359 | Two CHM launches ignore the ShellExecute result. The referenced files are absent in the supplied legacy directory. README currently supplies basic guidance. |
| CWork.cpp 45-194, 388-709 | Repeated ID parsing, sorting and filters mix UI and ADO state. Text quoting and locale-sensitive date expressions are inconsistent across grids. Use typed parameters. Preserve exact-ID lookup as a distinct feature. |
| CWork.cpp 213-235, 713-740 and FormT.cpp Button1Click | Modeless date editing writes both dates immediately on insert. The confirmation handler explicitly posts only dsEdit. A null departure can lose its meaning. No visible date-order check precedes the duration calculation. Test insert, cancel, open-ended stay and reversed dates. |
| CWork.cpp 242-276, 516-525 | Negative-only handlers allow zero capacity and zero payment at this layer. Clearing the value discards input. Access constraints could add checks. |
| CWork.cpp 298-326 and CWork.dfm 2629 | The active-stays report uses a dedicated query. The new general stay printout includes completed stays by default. Duration in days and an explicit active-only report remain missing. |
| CWork.cpp 757-774 | Payment reporting mutates the bound table sort before the try block. A sort exception bypasses that handler. |
| CWork.cpp 777-820 | Incident count is based on normalized full name and current dataset contents. Namesakes merge and filters can hide records. The Qt version links IDs but lacks per-resident totals. |
| CWork.cpp 823-870 | Payment and free-room loops advance bound datasets to EOF without restoring the cursor. Filters affect results. Free rooms depend on a status string. Available beds, vacant rooms and rooms with vacancies are different metrics. |
| CWork.dfm resident and room grids | Birth date, gender, resident phone/email, floor and room status are absent in Qt. Justify personal fields individually. Consider a separate maintenance flag so unusable beds are excluded. |
| CWork.dfm payment and stay lookups | Responsible staff for stays and payments, payment method and period are absent. The old total is labelled UAH and the new UI uses EUR. Do not copy amounts across currencies without an explicit conversion policy. |
| Project files | Mixed source encodings, generated field identifiers, global forms and vendor dependencies complicate clean builds. No automated legacy tests were found. No claim is made about the original executable or missing database. |

## Recommended sequence

1. Require explicit selections, make retries safe, expose stable IDs and add regression tests.
2. Establish versioned upgrades, restore tests and stricter money, bed and date checks.
3. Restore active-stay reporting and resident-specific incident counts. Decide which
   omitted fields are actually needed before collecting more personal data.
4. Split UI responsibilities, benchmark large datasets and test Windows packaging.
5. Review the public file list, choose a license and verify CI on a clean checkout.
