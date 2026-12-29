# Dormitory Manager user guide

## Dashboard

**Check capacity.** Occupancy counts beds in service. Maintenance, out-of-service and archived rooms do not contribute free beds. Open Rooms to inspect individual rooms.

**Review payments.** Receipts use the payment date. Rent balances use the billing month. A payment received today can settle an earlier month.

**Navigate.** Click a summary card to open its section. Use Ctrl+Tab and Ctrl+Shift+Tab to cycle through sections. Dashboard totals cover the whole residence.

## Rooms

**Inspect a room.** Select a row and choose View room to see current residents, stay history, floor and service mode.

**Change capacity.** Double-click the row to edit its number or bed count. Capacity must cover all current residents.

**Close a room.** Move or check out all residents before choosing Maintenance or Out of service. Choose In service to offer beds again.

## Residents

**Create a record.** Choose Add resident and enter a name. People can share a name, so verify the ID before editing.

**Update contact details.** Select a row and choose View profile. Check the current stay, payments and incidents before saving.

**Move a resident.** Open the profile and choose Move room. Select another room with a free bed. A move ends the old stay and starts the new one on the same day.

## Stays

**Check in.** Choose a resident without an active stay and a room with a free bed. Responsible staff is optional.

**Check out.** Select the active stay in Check out. Choose Completed stays to find the previous stay later.

**Correct dates.** Select a stay, choose Correct dates and preview the balances. A negative balance means money is due. A positive balance means credit. Changing either date requires another preview. Save dates records the correction.

Checkout day is excluded. Stays may meet on the same day but cannot overlap. End an active stay through Check out.

## Payments

**Record a payment.** Verify the resident ID, enter the amount in euros and choose a method and purpose. For rent, select Rent and enter a billing month in YYYY-MM format.

**Correct a receipt.** Select a row and choose View payment. Enter the full corrected amount and a reason. The history keeps the original receipt.

**Check the dates.** Payment date controls when money appears in Payment report. Billing month controls which rent balance it settles. A correction can change earlier totals.

## Rent balances

**Choose a month.** Previous and Next change the billing period. Select a resident to see nights and rates. Active stays are projected to month end.

**Read the balance.** A negative balance here means money is due. A positive balance means credit. Only Rent payments assigned to this month count.

**Review missing charges.** Check Room rates and Personal rates. A personal rate takes priority. Missing rate means the charge is unknown. Check stays indicates a problem with stay dates.

## Staff

**Add an employee.** Choose Add staff member, enter a name and select a position. Double-click an existing row to edit contact details.

**Assign responsibility.** The employee selected for an operation can differ from the operator signed in to the application. Resolve or reassign open incidents before archiving an employee.

**Sign-in access.** Staff records and login accounts are separate. Archiving an employee leaves sign-in access unchanged.

## Incidents

**Report an incident.** Select Report incident. Verify the resident ID, choose an employee and category, then enter the date and details. Future dates are unavailable.

**Review a report.** Double-click a row or press Enter. Change its status to In review or Resolved as appropriate. Only the latest description is stored.

**Find related reports.** Choose a resident by ID. Right-click a status or employee and choose Match this cell. A name match can include multiple people.

## Room service

**Check availability.** Choose a room and click Service mode. Review its occupancy before taking it out of service.

**Change mode.** Choose Maintenance or Out of service for an empty room. Return it to In service when ready. An occupied room must be vacated first.

Contact an administrator for capacity, floor or resident changes.

## Search and sort

**Search broadly.** Type part of a name, number or description in the search bar. Search ignores case.

**Find one ID.** Choose ID under Match, enter the complete number and press Enter. If nothing appears, clear the general search and check any resident or stay status filter.

**Match a value.** Right-click a cell and choose Match this cell. Clear the Exact value field to remove that condition. Exact matches and general search work together.

**Sort rows.** Click a column heading. Click again to reverse the order. The exact filter stays with its section until cleared or reset.

## Archive and history

**Archive a record.** In Rooms, Residents or Staff, select a row and choose Archive selected. End active stays and resolve outstanding incidents first. For staff, open incidents can also be reassigned.

**Restore a record.** Choose View archive in the same section. Search by name, number, ID or date, then choose Restore selected. Archived rooms keep their numbers.

**Review changes.** Activity log shows the operator, role and recorded changes in UTC. Archiving retains personal information and linked history.

## Backup and restore

**Create a backup.** Choose Back up and save to a new SQLite file. The copy is unencrypted. Store it privately and keep a separate copy away from this device.

**Restore carefully.** Choose Restore and select a trusted application backup. Confirm only if you intend to replace the current records and history. The application creates a recovery snapshot first.

**Accounts.** Sign-in accounts are stored separately and stay unchanged during a data restore.

## Demo mode

**Explore safely.** The demo uses fictional records in memory. Changes disappear when you exit. Backups are unavailable in this mode.

**Try another role.** Choose Switch role to explore a different workspace. The same sample records remain available during this session.
