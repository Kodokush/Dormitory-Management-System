# Follow a room move in the debugger

1. Start Dormitory with --demo. Select Alex Winter in Residents and choose
   View profile. The profile uses the ID from the selected proxy row.
2. In [residentprofile.cpp](../residentprofile.cpp), inspect loadProfile.
   The ResidentProfile data transfer object holds a snapshot of the current
   stay and resident-level totals. Payments and incidents are aggregated
   independently so two payments and three incidents do not produce six
   contributions to a sum.
3. Put a breakpoint in moveResident. Select Move room, choose B-202 and confirm.
   The transaction begins after the operator chooses a destination.
4. Inspect the active stay ID again under the write lock. A stale selection
   is rejected. Step over checkOut and checkIn. Both use the same connection.
   An exception rolls back both steps. No intermediate vacancy is committed.
5. Resume and close the updated profile. In Stays, search for Alex Winter.
   The old row now has a departure date. The new row is active.

The Days field starts over for each stay. Payments and incidents belong to
the resident and survive moves. The [rent calculation](RENT.md) uses both stays and counts the transfer night
in the destination room. Deposits remain separate from rent.

## Tests

- profileData checks totals, optional contact fields and stale updates.
- relocation checks capacity failure, rollback and stale stay IDs.
- profileWindow drives the actual move dialog and checks the residents table.
- backupWorkflow restores a version 1 snapshot and recovers version 2 contacts.
