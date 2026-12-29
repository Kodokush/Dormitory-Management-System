# Dormitory Manager

An English desktop application for small student residences. This is a new C++17 implementation of a C++Builder and Access diploma project. The application uses Qt 6 Widgets, Qt SQL and SQLite.

![Dashboard with fictional occupancy and payment data](docs/dashboard.png)

## Try it on Windows

[Download the latest release](https://github.com/Kodokush/Dormitory-Management-System/releases/latest)
or [build from source](#build-and-test).

Choose the x64 installer and open **Demo** from the Start menu, or extract
the entire ZIP and run **Demo.cmd**. No administrator account is required.
Use fictional records only. The regular executable stores data locally
outside the installation directory, including when launched from the ZIP.

To export a filtered list, open **Print / PDF** and choose **Export CSV**.
In Excel, import the file as UTF-8 with a comma delimiter. Cells starting
with formula characters are prefixed with an apostrophe for spreadsheet safety.

## Two-minute demo

Run `Dormitory.exe --demo` on Windows or `./Dormitory --demo` on Linux.
The demo uses a separate in-memory database. Reset demo restores fictional
records in one transaction. Closing the window discards the session.

1. Start with four rooms, three occupied beds and five available beds.
2. Check Lea Sommer into A-101. The available bed count drops to four.
3. Open Rooms and press Ctrl+F to find A-101. Press Enter on its row and try
   reducing capacity to one. The database prevents the change.
4. Check Lea out. Verify that Stays retains the completed stay.
5. Record a payment and find it by name in Payments.

Ctrl+Tab and Ctrl+Shift+Tab cycle through sections and clear the search. Double-click a room or resident
to edit it. The dashboard shows the entire residence. Occupancy is the
percentage of in-service beds in active stays, rounded to the nearest whole percent.
Monthly payments use the local calendar month. Latest check-ins include
completed stays. Cancelling a form preserves your search and section.

Select a row in **Rooms** and choose **View room** to see current residents,
completed stays and floor. In the demo, mark empty B-202 as **Maintenance**
and save. The dashboard now shows three occupied and three available beds.
Set it back to **In service** to reopen it. See [Room management](docs/ROOMS.md).

## Local access

Without `--demo`, the first launch prompts you to create an administrator.
This also applies to an existing residence database when upgrading from a
build without accounts. There is no default password. Keep the password safe.
Choose **Account** to create or disable accounts, change your password or sign out.

![Local sign-in form](docs/login.png)

The demo opens as administrator and offers **Switch role** for exploring the
four workspaces with fictional records. It never signs in to the local file.
The full dashboard and backups belong to administrators. Other roles see
summaries for their own responsibilities.

The application stores dormitory.sqlite and accounts.sqlite in the operating
system user's AppLocalDataLocation. The files are unencrypted. Use fictional
records only. Read [Local accounts and permissions](docs/ACCESS.md) before
backing up or moving data. Dates use the local calendar and payments use
integer euro cents.

## Dashboard

The four cards open Payments, Rent balances for the current month, Rooms
and Incidents. The chart covers the current month through today and the
previous five calendar months. Hover over the chart for exact values and
years. The four latest receipts are ordered by payment date, then ID.

In the demo, EUR 1025.50 has been received this month. Sam owes EUR 35.00.
Mina's credit does not offset Sam's balance. The dashboard flags residents
with missing charges separately. See [Dashboard calculations](docs/DASHBOARD.md).

## Resident profile

Open Residents, select one row and choose **View profile**. The profile shows
the current room, days in that room, lifetime payments in euros, last payment
date and incident history. Unresolved includes Open and In review. The totals
are calculated by resident ID, independently of any table filters.

![Resident profile with fictional data](docs/profile.png)

Use **Edit profile** to update the name and optional contact details. Double-clicking
a row still edits the name only. **Move room** is available during an active stay.
Choose a different room with a free bed and confirm. The previous stay ends today
and a new stay starts today. The original assignment survives a failed move.
See [the room move walkthrough](docs/PROFILE.md) for a debugger exercise.

## Offline help

Press **F1** in a workspace or click **Help** to open the current section
of the [user guide](docs/GUIDE.md). Search by topic or by a word in the
instructions. Clear the search to return to the original topic. The list
depends on the role and whether this is a demo or a local database.

![Help for stay dates](docs/help.png)

Choose **About** in Help to check the application build, Qt and SQLite
versions and the current storage mode. Press Esc to return to the guide.

![About Dormitory Manager](docs/about.png)

## Find and sort records

Use Ctrl+F for a partial search across columns. For a specific record,
choose **ID** under **Match**, enter the complete ID and press Enter to
select the matching row. Clear any conflicting search or scope first.

Right-click a cell and choose **Match this cell** to keep rows with the same
value. Clear the Exact value field to remove that condition. Click a column
heading to sort and click again to reverse the order. The six record tables
and Rent balances support the same controls. See [how filtering works](docs/UI.md).

## Archive and restore

Administrators can select a room, resident or employee and click **Archive selected**.
Open **View archive** in the same section to search and restore a record.
Completed stays, receipts, assignments and incidents retain their original
links. Archived rooms leave the vacancy count. Staff accounts are managed
separately. See [archive rules and walkthrough](docs/ARCHIVE.md).

## Correcting dates

As administrator, select a row in **Stays** and choose **Correct dates**.
Use **Preview** to check monthly balances before saving. For receipt dates
use **Payments** > **View payment** and enter a reason. See the
[walkthrough and test cases](docs/DATES.md).

## Responsible staff and activity log

Check-in, Move room and Record payment offer an optional **Responsible staff**
selector. The default is Unassigned. The Stays and Payments lists show the
employee attached to each original record, including in printed reports.
The account that performs an operation is recorded independently.

As administrator, open **Activity log** in the header to search by user,
role, record, employee, date or action. See [events and rollback](docs/ACTIVITY.md)
for coverage and limits.

![Activity log with fictional operations](docs/audit.png)

## Stay history

In Stays select All stays, Active stays or Completed stays. Click a heading
to sort, then use Print / PDF to export the matching rows. Days counts
elapsed calendar days from arrival to departure or today's local date.
A same-day stay is zero days. The value is calculated when the query runs.

![Active stays and elapsed days](docs/stays.png)

## Staff directory

Open Staff and search for `Technician`. Press Enter on the matching row,
change the position to Accountant and save. Click a column header to sort.
Use Add staff member to create a record. A name and position are required.
Phone and email are optional and receive basic format checks.

![Staff directory after changing a position](docs/staff.png)

The four positions are seeded from the original diploma's pick list.
A foreign key links each employee to one position. Positions are job titles
and grant no application permissions. On startup, existing SQLite databases
gain the new tables without inserting demo staff.

## Incidents

Open Incidents and choose Report incident. Select a resident, an assigned
staff member and a category. Enter a date up to today and describe the event.
New reports start as Open. Double-click a report or press Enter to edit it,
change its assignee or mark it In review or Resolved. Search includes details.
Only the latest version of each report is stored.

Choose a resident by ID to isolate their records, even when names match.
Showing 1 of 3 means one row matches the search among three incidents for
the selected resident. Clear both the search and exact match to print all three.

Details wrap to the available width, including line breaks and long words.
Rows resize with the window. Scroll vertically to read very long descriptions.

![Incident descriptions with automatic row heights](docs/incidents.png)

![Incident filter and resident identifiers](docs/incident-filter.png)

## Payments and corrections

Choose **Record payment**, select a resident and enter the amount in euros.
Method and purpose can stay Unspecified. The optional billing month uses
YYYY-MM. The receipt date is the local date of entry.

Select a payment and click **View payment** or press Enter. To correct a
mistake, enter the full replacement amount, check the other fields and
give a reason. **Save correction** adds a dated version to the history.
The resident stays fixed. Correcting the payment date moves the receipt to the
correct reporting month. It does not record a refund. Rent balances use the corrected billing month and purpose.

![Payment correction history using fictional data](docs/correction.png)

## Rent balances

Open **Rent balances** in the demo. Alex has paid in full, Mina has a credit
of EUR 10.50 and Sam still owes EUR 35.00. Select a row to inspect the rates
and nights. Choose **Room rates** to set a monthly price per resident or
**Personal rates** to override it for one person. Both editors show history.

![Rent balances using fictional payments and monthly rates](docs/rent.png)

Only payments marked Rent with a matching billing month are allocated.
A negative balance indicates an outstanding amount. The month is projected
through its last night for open stays. See [calculation rules and debugger
exercise](docs/RENT.md) before entering rates for older months.

## Payment reports

Open Payments and select Payment report. Enter an inclusive date range or
choose This month or This year for totals through today. The report covers
all residents, independently of the search field. Each bar shows the share
of the period total for a month with payments. Amounts are summed in cents.

Export CSV writes one row per displayed month with the date range, month,
payment count and amount in euros. The file contains no resident names.

![Report with sample payments across two months](docs/report.png)

## Print preview and PDF export

Select Print / PDF in Rooms, Residents, Stays, Payments, Rent balances, Staff or Incidents.
The preview captures the current search results in their displayed order,
including rows outside the viewport. For monthly totals, use Print / PDF
inside Payment report. Choose Export PDF for an A4 file or Print to open
the system print dialog. Wide tables use landscape orientation.

Reports can contain contact details and incident descriptions. Use fictional
data only and keep exports outside the source directory.

## Numeric input

The two step buttons adjust beds by one bed or payments by one euro.
Type the amount directly to enter cents. Arrow keys also work in the field.

![Payment controls](docs/payment.png)

## Build and test

Use CMake 3.21 or later with a Qt 6 desktop kit including Qt Network, Qt Print Support, Qt Test and the QSQLITE driver. On Windows choose MSVC x64. Open CMakeLists.txt in Qt Creator or use a developer shell with Qt on PATH.

    cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

Adjust the Qt path for your installation. Tests use an in-memory database and a disposable SQLite file for upgrade checks.

For a single-configuration build in an MSVC developer shell, add
`-G Ninja -DCMAKE_BUILD_TYPE=Release` to the configure command in a fresh
build directory. Keep the Qt bin directory on PATH when running tests.

## Concurrent edits

If someone changes a room, resident, employee or incident while you edit it,
Save checks the original fields. A conflict leaves the stored record intact.
**Keep draft** keeps the editor open for copying. **Discard and refresh**
drops your unsaved edits and reloads the table. Reopen the row before editing
again. Drafts are held only while the dialog is open.

See [how concurrent edits are handled](docs/CONCURRENCY.md).

## Back up and restore

Run without `--demo` to use the file-backed database. In the sidebar choose
**Back up** and select a new .sqlite file. Keep a copy on separate storage.
Backups contain residence data in plain SQLite format. Local accounts are excluded. They are unencrypted.

Close other instances before restoring. Choose **Restore**, select a trusted
version 1, 2, 3, 4, 5, 6, 7 or 8 backup created by this application and confirm replacement. This
replaces all records, including changes made after the snapshot. Cancel is
the default. A recovery snapshot is saved in the backups folder beside
dormitory.sqlite before the replacement starts. The success dialog displays
its path. To undo a restore, select that snapshot in Restore.

The demo uses a temporary database and hides both controls. See
[Backup design and tests](docs/BACKUP.md) for limitations.

## Saving safely

Select a resident explicitly for each payment or check-in. Select a room for
check-in and an active stay for check-out. If a message says Changes saved,
Retry reloads the screen only. Starting another payment creates another record.

See [How a payment is saved](docs/WRITE_PATH.md) for a code walkthrough,
schema versioning and regression tests.

For a first debugging exercise, see [Trace a resident save in Visual Studio](docs/DEBUGGING.md).

## Design

- `main.cpp` selects storage, starts the session loop and opens the appropriate workspace.
- `audit.cpp` records business events and exposes an administrator-only log query.
- `access.cpp` handles local accounts, password verification and role checks.
- `accountui.cpp` contains sign-in, account administration and the three restricted workspaces.
- `printing.cpp` uses one paginated renderer for preview, PDF and printing.
- `rent.cpp` calculates monthly balances from stays, rate history and current
  receipts. `rentpage.cpp` handles month selection, filters, printing and rate entry.
- `payments.cpp` records payments, reconstructs history and checks corrections.
  `dates-v7.sql` selects the latest revision and receipt date for every total.
- `dashboarddata.cpp` combines occupancy, rent balances, payment reports and incidents.
  `dashboard.cpp` draws the chart and presents navigation cards and activity lists.
- `views.cpp` implements MainWindow, navigation, actions and reload handling.
- `residentprofile.cpp` loads a resident summary and coordinates transactional moves.
- `roomprofile.cpp` reads stay history and validates room settings.
  `profiledialog.cpp` presents both profiles, the contact editor and room picker.
- `rooms-v3.sql` derives room status and blocks active stays in closed rooms.
- `forms.cpp` implements edit dialogs and the check-in, checkout and payment forms.
- `tablepage.cpp` defines the six table pages. Each owns a SQL model and a
  filter proxy. All rows are fetched for local search on small datasets.
- `theme.qss` is the Qt style sheet embedded in the UI library.
  See [the UI walkthrough](docs/UI.md) for a debugger exercise.
- `directoryrepository.cpp` contains room and resident list queries and writes.
  MainWindow receives a DirectoryService built with a repository reference.
- `services.cpp` validates writes and translates common database failures
  into actionable messages. Bound parameters keep input separate from SQL.
- `storage.cpp` opens one connection on the GUI thread and initializes the
  embedded schema. Separate SQL statements with a `-- statement` line so
  semicolons inside triggers remain intact.
- `schema.sql` derives availability from active stays. A partial unique
  index limits each resident to one active stay. SQLite triggers guard
  inserts, moves, reopening stays and capacity reductions.
- `tests.cpp` exercises services, direct SQL writes and offscreen Qt widgets.

See [migration notes](MIGRATION.md) for project history and limitations.
