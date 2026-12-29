# Monthly rent balances

## Try the demo

1. Open Rent balances. Active demo stays start on the first of this month.
   Select Sam Rivera to inspect the personal rate of EUR 330.00. With EUR
   295.00 allocated, the balance is EUR -35.00.
2. Open Personal rates, select Sam and enable Use room rate from this month.
   Saving restores the B-201 rate of EUR 350.00. Sam now owes EUR 55.00.
3. Record a payment of EUR 55.00 for Sam with purpose Rent and the displayed
   billing month in YYYY-MM format. Check that the balance becomes zero.
4. Choose Previous to inspect Noah's completed stay. Reset demo restores the
   original sample rates, payments and stays.

![Room rate history with an effective month](rates.png)

## Rate history

A room rate applies to each resident, regardless of occupancy. A personal
rate follows the resident across room moves. It takes precedence until a
personal entry explicitly switches back to room pricing. A zero rate is
allowed for a waiver. A missing rate requires review.

Each save appends an entry with an effective month and a UTC creation time.
For each target the latest applicable month wins. The largest entry ID wins
within a month. A later scheduled rate takes effect on its own date.
Backdating recalculates past balances. These are live estimates, without
locked invoices, due dates, late fees, automatic carry-forward or refunds.

## Calculation

[The rent query](../rent.cpp) groups current Rent receipts by resident for
the requested billing month before joining stays. A payment remains one
receipt even when its resident used more than one room. Deposits, utilities,
unclassified payments and payments without a billing month do not count.
The payment report uses the latest corrected receipt date. See [date corrections](DATES.md).

The arrival night is included and the departure night is excluded. A same-day
stay contributes zero nights. Open stays project through the selected month.
Multiply each monthly rate in cents by its occupied nights, add the products
and divide once by the number of calendar days, rounding half up to cents.

For February 2024, ten nights at EUR 290 per month and nineteen at EUR 580
produce (29000 * 10 + 58000 * 19) / 29 = 48000 cents. A personal rate of EUR
350 would replace both prices and yield EUR 350 for the full month.

Balance equals allocated rent payments minus the charge. The summary adds
negative and positive balances separately for visible rows. Missing rates
and overlapping stays have no reliable charge and are excluded from both
totals. An allocated payment without a stay appears as No stay with a credit.
Residents with neither billable nights nor assigned payments are omitted.
Search also filters the printed table.

## Debugging

In Visual Studio, set a breakpoint on the line that updates `weighted` in
[rent.cpp](../rent.cpp). Open Rent balances. Inspect `rate`, `nights` and
`days` for each stay. In [tests.cpp](../tests.cpp), rentCalculation uses the
leap-year example and rentWindow checks the visible status after a rate edit.
The backupWorkflow test restores a version 4 file and then recovers rates.
