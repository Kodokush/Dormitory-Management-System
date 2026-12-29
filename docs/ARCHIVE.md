# Archive and restore

## Walkthrough

1. Start the demo as Administrator. In Residents select Noah Bell, choose
   Archive selected and confirm. The active directory no longer lists him.
2. Open Payments and search for Noah. His five existing receipts remain
   visible. The Record payment selector excludes him.
3. Return to Residents, open View archive, search for Noah, select his row and
   click Restore selected. His original ID and history are available again.
4. Open Activity log and search for Resident #5 to see both actions.

![Search and restore a resident](archive.png)

## Rules

| Directory | Before archiving | While archived |
| --- | --- | --- |
| Rooms | End active stays or move the residents | The number remains reserved. The room is excluded from occupancy totals and new stays. |
| Residents | End the active stay and resolve incidents | Existing balances and receipts remain. Restore before accepting a new payment. |
| Staff | Resolve or reassign incidents | Historical assignments remain visible. Disable sign-in separately in Manage accounts. |

The archive is administrator-only. Restore a linked record before editing a
resolved incident. Existing payments and completed stays keep their separate
correction workflows. Archiving retains personal information and does not
erase it. Backups preserve the archive as of their creation.

## Trace the write

[archiveui.cpp](../archiveui.cpp) asks for confirmation before starting a
transaction. [Archive::change](../archive.cpp) checks access and rechecks the
displayed name or room number under a write lock. Only predefined column and
table names enter SQL. User values are bound separately.

[Schema version 8](../archive-v8.sql) uses a marker with exactly one foreign
key. Each directory entry can have at most one marker. A trigger checks
occupancy and unresolved incidents on insertion, including during restore.
The active views exclude marked records. History queries use the base tables.
Restoring deletes only the marker. Both operations append an event in the
same transaction.

Set breakpoints in Archive::change and Archive::requireActive. Filtering
choices in the UI is insufficient when a second window archives an item
after a form opens. The write services check again inside the transaction.

See archiveRules, archiveDialog and backupWorkflow in [tests.cpp](../tests.cpp).
