# Follow a search through the application

1. [main.cpp](../main.cpp) opens storage before constructing MainWindow.
   Qt owns child widgets through the parent tree. The stack-allocated main
   window is destroyed when the event loop returns.
2. [views.cpp](../views.cpp) creates a TablePage for each TableDefinition.
   The definition keeps the title, query and empty-state message together.
   The dashboard is separate because it contains several summaries and lists.
3. Start with `--demo`, open Rooms and type `A-102`. Set a breakpoint in
   [TablePage::setFilter](../tablepage.cpp). The search field emits
   textChanged. Each connected page passes the text to its proxy.
4. Compare the SQL model's four rows with the proxy's one visible row.
   No SQL write occurs. Search for `missing` to see updateVisibility switch
   from the table to the no-match message. Clear the field to see all rooms.
5. [standaloneTable](../tests.cpp) exercises this behavior without creating
   the main window. It also checks that a reload preserves a filter.

## Trace an exact match

In the demo, open Incidents and right-click Kim Novak under Assigned to.
Choose Match this cell. Type music in the main search field. Both conditions
must match, as must any selected resident. Clearing the main search leaves
the exact value in place. Switching columns clears the previous exact value.
The exact match is local to the section and survives a normal refresh.

[ColumnFilter](../columnfilter.cpp) stores one literal value and a column.
An empty input clears the filter. Matching a blank cell from the context
menu explicitly selects empty values. Matching ignores case and compares
the complete displayed text. Use 20.00 for a payment of EUR 20. Names can
be shared, so choose an ID column to distinguish records. Press Enter in
the ID filter to select the matching row when one is visible.

Set breakpoints in RecordProxy::filterAcceptsRow and lessThan in
[tablepage.cpp](../tablepage.cpp). The proxy checks the exact field and
delegates partial search to Qt. Sorting payment amounts compares integer
cents. ISO dates sort chronologically as text. Print snapshots use the
filtered proxy in its current order. Payment report has its own date range.

[Rent balances](../rentpage.cpp) uses a QTableWidget. Sorting is paused
during population to keep each row together. After a sort the filter runs
again because hidden rows are addressed by position. The totals and print
preview exclude hidden rows. Dashboard totals are independent.

Regression tests in [tests.cpp](../tests.cpp) cover duplicate names, ID 1
versus 10, literal brackets, empty cells, signed amounts, filtered printing
and sorting after a refresh. All rows are loaded locally for small datasets.

## Trace the offline guide

The administrator sidebar in [views.cpp](../views.cpp) and the role window
header in [accountui.cpp](../accountui.cpp) use the same help button.
A callback reads the active page when the button or F1 is pressed. It lets
the two windows use different navigation widgets.

[help.cpp](../help.cpp) loads [GUIDE.md](GUIDE.md) from the Qt resource
system. Each level-two heading is a topic key. Keep these headings aligned
with section titles when renaming a page. Only the applicable topics enter
the list and its search results. The guide contains no private data.
Visibility in Help is independent of permission checks in services.

[CMake](../CMakeLists.txt) generates version.h from
[version.h.in](../version.h.in). The development suffix identifies an
unreleased build. About reads the Qt runtime version and asks the current
SQLite connection for its engine version. It displays no paths or account
names.

Set a breakpoint in showHelp, open Stays and press F1. Inspect initial and
topics. Try the same in the technician workspace. The tests helpGuide,
helpShortcut, roleHelp and backupWorkflow cover demo help, key dispatch
on a virtual display, restricted tabs and the local backup instructions.

## Where to make changes

- Change colors, spacing and borders in [theme.qss](../theme.qss). Rebuild
  to embed changes. No separate style file is needed beside the executable.
- Find each page in tableDefinitions. Room and resident queries live in directoryrepository.cpp.
- Change room and resident dialogs in [editEntry](../forms.cpp).
- Change navigation and save recovery in [MainWindow](../views.cpp).

## Remaining boundaries

DirectoryService receives its write repository at construction. The room and
resident list queries are static SQL helpers. Other page definitions still
contain SQL. All pages load and refresh together on Qt's default connection.

## Follow a stay filter

1. Set a breakpoint in TablePage::loadRows in tablepage.cpp after startup.
2. Select Stays and choose Completed stays. Check scope->currentData().
   All, Active and Completed use 0, 1 and 2. SQLite checks the departure
   column in activityqueries.cpp. The display label is independent of the test.
3. Compare model->rowCount() with proxy->rowCount() after entering text.
   The first counts the selected SQL result. The second counts visible matches.
4. Print / PDF snapshots the proxy and calls reportSubtitle for the scope.

Incidents binds the resident ID instead. Selecting All residents binds NULL.
QSignalBlocker prevents partial filters while the combo box is repopulated.
The selected ID survives a refresh if the resident still exists.
