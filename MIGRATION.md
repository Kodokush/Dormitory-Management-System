# Migration notes

## Original diploma

The original C++Builder application used VCL forms, ADO tables backed by
Microsoft Access and FastReport. The comparison below comes from reading
the original source. The legacy application was not run during this review.

## AI-assisted rewrite

The new implementation uses C++17, Qt Widgets and SQLite. AI assistance
was used for implementation, refactoring, tests and documentation.
No Access records or legacy binaries are included.

| Original workflow | Current implementation |
| --- | --- |
| Locate a record by ID | Exact ID match with Enter to select the result |
| Maintain rooms and residents | Room status, floor, stay history, resident contacts and transactional room moves |
| Manage accommodation dates | Local dates, elapsed days, corrections with a balance preview, active and completed stay reports |
| Track payments | Integer cents, method, purpose, billing month and correction history |
| Staff directory | Add, edit, search and sort staff with four predefined positions |
| Violations | Incident counts by resident ID, staff assignments, categories, dates and editable status |
| Date-range payment totals | Inclusive SQLite date filter, monthly breakdown and CSV export |
| FastReport previews and printable documents | Qt Print Support preview, system printing and PDF export for six record tables, rent balances and monthly totals |

Use Match for exact IDs. General search can match multiple IDs. Historical rows display current resident
and room names. SQLite enforces active capacity. The date correction service checks
historical stays against current capacity and rejects resident overlaps.
Monthly rent calculations flag existing overlaps for manual review.
Local accounts and role-specific workspaces extend the diploma. See
[Local access](docs/ACCESS.md) for the application boundary and limitations.

## Feature coverage

The six VCL tabs have working Qt counterparts. Coverage is based on the
revised source and form bindings. The original Access database, help files
and executable were unavailable. No claim of identical runtime behavior or
data import is made.

| Area | Evidence in the diploma | Remaining difference |
| --- | --- | --- |
| Residents | CWork.dfm, TabSheetResidents | Date of birth and sex are absent. Review whether either is needed before collecting personal data. |
| Rooms | TabSheetRooms and ButtonCountFreeRoomsClick | The original counted a manually selected free status. The new view lists rooms with vacancies and counts beds. A separate count of completely empty rooms is absent. |
| Stays | TabSheetPlaces, DBNavigator1Click, FormT.cpp | Check-in staff can be assigned. Date corrections include a rent preview. A separate room ID column is missing. |
| Payments | TabSheetPayment | Payment date defaults to today and can be corrected with a reason. The responsible employee is optional and independent of the operator. Billing uses a calendar month. |
| Staff | TabSheetWorkers | Name, position, phone and email are supported. Login accounts are separate from staff records. |
| Incidents | TabSheetViolation and ButtonViolationClick | Counts use resident IDs to disambiguate names. Staff assignment exists. Match the Assigned to column to filter by the displayed employee name. |
| Navigation | Locate, Filter and Sort handlers in CWork.cpp | General search, exact ID lookup, cell matching and header sorting cover all six original sections and Rent balances. |
| Record removal | TDBNavigator controls | Rooms, residents and employees support reversible archiving. Financial and stay history is retained. |
| Reports | N3, N4, N5, N8, N9, N10 | Preview, print and PDF cover all six subjects, including active stays. Original FastReport layouts and missing source columns are not reproduced. |
| Help | N6Click and N7Click | F1 opens the current section of the offline guide. Help includes a searchable topic list and About. |

## Next milestones

1. Review usability and decide which legacy personal fields are required.
2. Verify a clean build and packaged launch outside the development machine.
   Review the public repository contents and screenshots before publication.

## Before publishing

Use this directory as the repository root. Review tracked files and screenshots
for personal information. Exclude local databases, build outputs, Qt binaries
and original diploma sources. Choose a license before offering reuse rights.
