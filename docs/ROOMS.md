# Room management

Choose **Rooms**, select a room and click **View room**. Double-clicking a row
still edits its number and capacity. The profile shows the saved status,
current residents and completed stays. Floor is an optional label of up to
24 characters, so labels such as Ground floor and B1 are possible.

![Room with a current resident and a completed stay](room.png)

## How availability works

The operator selects In service, Maintenance or Out of service. The latter
two modes close the whole room until someone reopens it. Closing an occupied
room requires moving or checking out its residents first. There is no
scheduled reopening or partial bed closure.

[rooms-v3.sql](../rooms-v3.sql) adds optional settings keyed by room ID.
Existing rooms default to In service with a blank floor. The availability
view counts physically empty beds. The room_overview view exposes bookable
beds and derives Available or Full for in-service rooms. Both check-in
and transfer pickers require a positive bookable count.

With three occupied beds out of eight, closing a vacant two-bed room leaves
three bookable beds. Occupancy becomes 3 / 6 = 50%. When all rooms are
closed, the dashboard displays 0% and no available beds.

## Write path

[profiledialog.cpp](../profiledialog.cpp) collects edits.
[roomprofile.cpp](../roomprofile.cpp) rechecks the room identity, saved
settings and occupancy under a SQLite write lock. Database triggers also
reject direct inserts and updates that would combine an active stay with a
closed room. Completed stays remain valid. A failed transfer rolls back the
checkout in the same transaction.

In [tests.cpp](../tests.cpp), roomRules exercises both directions of the
constraint and a stale edit. roomWindow checks the modal form and refreshed
table. backupWorkflow checks file upgrades and older backup restores.

## Debugging exercise

1. Start a Debug session with `--demo` and set a breakpoint on the call to
   `writeTransaction` inside `saveRoomSettings`.
2. Open B-202, select Maintenance and save. Inspect `original.mode` and
   `mode` in Locals. The first is the saved value and the second is the draft.
3. Step into the transaction in [storage.h](../storage.h). Watch the query
   check for recent changes before writing. Resume and inspect the dashboard.
4. Open A-102. The service mode control is disabled while a resident lives there.
