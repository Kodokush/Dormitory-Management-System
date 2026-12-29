# Backup and restore walkthrough

## Creating a snapshot

The sidebar in [views.cpp](../views.cpp) asks for a destination.
[Backup::create](../backup.cpp) runs SQLite's VACUUM INTO command through
a bound path. SQLite reads a consistent snapshot, including committed
changes in the write-ahead log. A plain copy of the main file could miss them.

A QTemporaryDir inside the destination directory owns the staging file.
The application verifies the snapshot before renaming it to a new filename.
It refuses to overwrite an existing backup.

## Compatibility of upgraded rooms

An older rooms table uses the same columns and order but lacks the nonblank
number constraint. The verifier recognizes the two specific layouts, allowing
spacing around punctuation. It also checks room numbers and capacities before
copying data. Other schema differences still require exact agreement with
the destination. The fileUpgrade test transfers a backup to a fresh database
and rejects a blank number and a changed capacity constraint.

## Restoring a snapshot

1. The confirmation dialog defaults to Cancel. Choose only trusted files.
2. Open the source read-only on a separate connection. Hold a read transaction
   so validation and import see the same version. Check the schema version,
   integrity, references and table definitions.
3. Save a separate recovery snapshot. Acquire a write lock with BEGIN IMMEDIATE.
   Check data_version to detect another connection committing during backup.
4. Delete child rows before parent rows. Insert parents first, preserving
   original IDs. Copy values using bound parameters. The live schema and its
   constraints remain in place. The application does not install SQL objects
   from the backup.
5. Check references and commit. If copying fails, roll back the transaction.
   Reload the UI separately so a refresh retry cannot repeat a restore.

## Resource ownership

ReadOnlyFile owns a unique Qt SQL connection name. Its destructor removes
the connection after local queries and database handles leave scope.
QTemporaryDir removes its staging directory on scope exit. Both use RAII
so exceptions follow the same cleanup path as normal returns.

## Local accounts

The backup covers dormitory.sqlite only. Restoring residence data preserves
the local sign-in accounts. Keep accounts.sqlite separate and private.
See [Local access](ACCESS.md) before moving an installation.

## Limits

Version 8 accepts matching table definitions from versions 1 through 8.
Archive markers are restored after the related records. Older snapshots have
no archive markers, so all directory entries in those snapshots are active.
Earlier snapshots use the original receipt date for every payment revision.
Restoring a snapshot replaces assignment and event history, then records
a restore event under the current administrator. Versions 1 through 5 have
no assignment or event tables. Restoring those versions leaves previous
stays and payments unassigned. The recovery copy retains the pre-restore log.
Event history includes operator names and may include employee names.
Account credentials are stored separately.
Versions 1 through 4 lack rates. Restoring one clears rate history. Review
Missing rate rows before relying on totals. The automatic recovery snapshot
includes the rate history that existed before the restore.
Versions 1 through 3 contain original payment amounts only. Restoring one
replaces all newer payment details and corrections with that snapshot. Version 1
has no resident contacts. Versions 1 and 2 have no room settings. Restoring
an older backup clears the missing fields and defaults rooms to In service.
Review maintenance closures before the next check-in. The recovery snapshot
retains the previous contacts, room settings and payment history. The operation runs on
the UI thread and is designed for small local databases. Recovery files
are unencrypted and retained until removed manually. A local recovery
snapshot cannot protect against loss of the device. Restore requires a
working application database and cannot repair startup corruption.

See backupWorkflow in [tests.cpp](../tests.cpp) for the temporary-file
round trip, cancellation and an injected failure during incident insertion.
