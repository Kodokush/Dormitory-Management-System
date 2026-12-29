# Optimistic concurrency control

## Why this matters on one PC

Two normal launches under one Windows account open the same per-user file.
A single operator can leave a form open, update the row in a second process,
then return to the stale form. SQLite serializes writes but cannot infer
which values the operator saw earlier. Each demo process has a separate
in-memory database, so two demo windows cannot reproduce this case.

## A two-editor example

Two editors open resident 7, Alex. One saves Alex Green. The second tries to
save Alex Blue. The second update binds Alex Blue, 7 and Alex in that order.

```sql
UPDATE residents SET name = ? WHERE id = ? AND name = ?
```

The current name is Alex Green. SQLite updates zero rows. The service raises
`EditConflict` and the editor keeps the draft available for copying.

![Conflict warning with the two available actions](conflict.png)

## Follow the code

1. [directoryrepository.h](../directoryrepository.h) defines `Original<T>`, an ID and a copy of the
   original editable fields. An empty `std::optional` requests an insert.
2. [forms.cpp](../forms.cpp) captures the displayed room or resident values.
   It reads the original staff or incident fields in
   the same query used to populate the editor.
3. [directoryrepository.cpp](../directoryrepository.cpp) for rooms and residents and
   [services.cpp](../services.cpp) for staff and incidents compare those fields in the UPDATE itself.
   A separate SELECT followed by an unconditional UPDATE would let another
   writer commit between the check and the write. Room numbers use BINARY
   comparison here so a case-only edit counts as a change even though the
   uniqueness constraint ignores ASCII case.
4. [forms.cpp](../forms.cpp) offers Keep draft and Discard and refresh.
   In [views.cpp](../views.cpp), finishEdit separates a refresh request from
   a successful write so the user never sees a false save confirmation.
5. [tests.cpp](../tests.cpp) contains competingEditors, which uses two SQLite
   connections to a disposable file, and conflictDialog, which exercises both
   choices in Qt. Run either test by passing its name to workflow_tests.

## Trade-offs

The application holds no write transaction while the user is typing.
Comparing original values requires no additional revision column.
If any editable field changes, even one the second editor did not touch, the
application rejects the entire edit. It does not merge drafts automatically.

The comparison detects differences in current values, not every intervening
write. An edit that changes a value and then restores it is indistinguishable
from no change. A deleted and recreated row with the same ID and fields has
the same limitation. New editable fields must be included in the comparison.
Other windows do not refresh automatically. SQLite lock errors remain distinct
from a successful UPDATE that matched zero rows.

## Payment corrections

Two open windows may both show the same amount. The first operator corrects
it, then another correction restores the old amount. Comparing amounts alone
cannot detect this sequence. The payment snapshot includes a revision number
that increases with each correction. The service reloads the snapshot under
a write lock, checks the revision and the displayed values and appends the
next version. A rejected edit leaves the form open so the operator can copy
the reason and reopen the payment. See [the debugger exercise](WRITE_PATH.md).
