#include "activityqueries.h"

QString ActivityQueries::stays()
{
    return R"(
SELECT s.id AS ID, r.name AS Resident, r.id AS "Resident ID", rooms.number AS Room,
       s.arrival AS "Check-in", coalesce(s.departure,'Active') AS "Check-out",
       CAST(julianday(coalesce(s.departure,date('now','localtime'))) - julianday(s.arrival) AS INTEGER) AS Days,
       coalesce(worker.name,'Unassigned') AS "Responsible staff"
FROM stays s
LEFT JOIN assignments a ON a.stay=s.id
LEFT JOIN staff worker ON worker.id=a.staff_id
JOIN rooms ON rooms.id=s.room
JOIN residents r ON r.id=s.resident
WHERE CASE ? WHEN 1 THEN s.departure IS NULL
             WHEN 2 THEN s.departure IS NOT NULL
             ELSE 1 END
ORDER BY s.id DESC
)";
}

QString ActivityQueries::incidents()
{
    return R"(
SELECT i.id AS ID, i.occurred AS Date, r.name || ' (#' || r.id || ')' AS Resident,
       i.category AS Category, s.name AS "Assigned to", i.status AS Status, i.details AS Details
FROM incidents i
JOIN residents r ON r.id=i.resident_id
JOIN staff s ON s.id=i.staff_id
WHERE i.resident_id = coalesce(?, i.resident_id)
ORDER BY i.occurred DESC,i.id DESC
)";
}

QString ActivityQueries::residents()
{
    return "SELECT id, name FROM residents ORDER BY name,id";
}
