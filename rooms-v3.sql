CREATE TABLE IF NOT EXISTS room_settings (
    room INTEGER PRIMARY KEY REFERENCES rooms(id) ON DELETE CASCADE,
    floor TEXT NOT NULL DEFAULT '' CHECK(length(floor) <= 24),
    mode TEXT NOT NULL DEFAULT 'In service' CHECK(mode IN ('In service','Maintenance','Out of service'))
);
-- statement
CREATE VIEW IF NOT EXISTS room_overview AS
SELECT a.id, number, capacity, capacity-a.free AS occupied,
       CASE WHEN mode IS NULL OR mode='In service' THEN a.free ELSE 0 END AS free,
       coalesce(floor,'') AS floor, coalesce(mode,'In service') AS mode,
       CASE WHEN mode <> 'In service' THEN mode
            WHEN a.free=0 THEN 'Full' ELSE 'Available' END AS status
FROM availability a LEFT JOIN room_settings r ON r.room=a.id;
-- statement
CREATE TRIGGER IF NOT EXISTS enforce_stays_insert
BEFORE INSERT ON stays
WHEN NEW.departure IS NULL AND EXISTS (SELECT 1 FROM room_settings WHERE room=NEW.room AND mode <> 'In service')
BEGIN
    SELECT RAISE(ABORT, 'Room unavailable');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS enforce_stays_update
BEFORE UPDATE ON stays
WHEN NEW.departure IS NULL AND EXISTS (SELECT 1 FROM room_settings WHERE room=NEW.room AND mode <> 'In service')
BEGIN
    SELECT RAISE(ABORT, 'Room unavailable');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS enforce_room_settings_insert
BEFORE INSERT ON room_settings
WHEN NEW.mode <> 'In service' AND EXISTS (SELECT 1 FROM stays WHERE room=NEW.room AND departure IS NULL)
BEGIN
    SELECT RAISE(ABORT, 'Room occupied');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS enforce_room_settings_update
BEFORE UPDATE ON room_settings
WHEN NEW.mode <> 'In service' AND EXISTS (SELECT 1 FROM stays WHERE room=NEW.room AND departure IS NULL)
BEGIN
    SELECT RAISE(ABORT, 'Room occupied');
END;
