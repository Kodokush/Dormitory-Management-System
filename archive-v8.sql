CREATE TABLE IF NOT EXISTS archive (
    id INTEGER PRIMARY KEY,
    room INTEGER UNIQUE REFERENCES rooms(id) ON DELETE CASCADE,
    resident INTEGER UNIQUE REFERENCES residents(id) ON DELETE CASCADE,
    employee INTEGER UNIQUE REFERENCES staff(id) ON DELETE CASCADE,
    archived TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CHECK ((room IS NOT NULL)+(resident IS NOT NULL)+(employee IS NOT NULL)=1)
);
-- statement
CREATE TRIGGER IF NOT EXISTS check_archive BEFORE INSERT ON archive
BEGIN
    SELECT RAISE(ABORT,'End the active stay before archiving this record.')
    WHERE EXISTS (SELECT 1 FROM stays WHERE departure IS NULL AND (resident=NEW.resident OR room=NEW.room));
    SELECT RAISE(ABORT,'Resolve open incidents before archiving this resident.')
    WHERE EXISTS (SELECT 1 FROM incidents WHERE resident_id=NEW.resident AND status<>'Resolved');
    SELECT RAISE(ABORT,'Resolve or reassign open incidents before archiving this employee.')
    WHERE EXISTS (SELECT 1 FROM incidents WHERE staff_id=NEW.employee AND status<>'Resolved');
END;
-- statement
CREATE VIEW IF NOT EXISTS active_rooms AS
SELECT * FROM room_overview r WHERE NOT EXISTS (SELECT 1 FROM archive WHERE room=r.id);
-- statement
CREATE VIEW IF NOT EXISTS active_residents AS
SELECT * FROM residents r WHERE NOT EXISTS (SELECT 1 FROM archive WHERE resident=r.id);
-- statement
CREATE VIEW IF NOT EXISTS active_staff AS
SELECT * FROM staff s WHERE NOT EXISTS (SELECT 1 FROM archive WHERE employee=s.id);
