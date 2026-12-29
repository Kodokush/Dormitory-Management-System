-- Enable foreign keys on the connection before starting the migration.
CREATE TABLE IF NOT EXISTS residents (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL CHECK(length(trim(name)) > 0)
);
-- statement
CREATE TABLE IF NOT EXISTS rooms (
    id INTEGER PRIMARY KEY,
    number TEXT NOT NULL UNIQUE COLLATE NOCASE CHECK(length(trim(number)) > 0),
    capacity INTEGER NOT NULL CHECK(capacity > 0)
);
-- statement
CREATE TABLE IF NOT EXISTS stays (
    id INTEGER PRIMARY KEY,
    resident INTEGER NOT NULL REFERENCES residents,
    room INTEGER NOT NULL REFERENCES rooms,
    arrival TEXT NOT NULL DEFAULT (date('now','localtime')),
    departure TEXT CHECK(departure >= arrival)
);
-- statement
CREATE UNIQUE INDEX IF NOT EXISTS one_active_stay ON stays(resident) WHERE departure IS NULL;
-- statement
CREATE TABLE IF NOT EXISTS payments (
    id INTEGER PRIMARY KEY,
    resident INTEGER NOT NULL REFERENCES residents,
    cents INTEGER NOT NULL CHECK(cents > 0),
    paid TEXT NOT NULL DEFAULT (date('now','localtime'))
);
-- statement
CREATE VIEW IF NOT EXISTS availability AS
SELECT rooms.id, number, capacity, capacity-count(stays.id) AS free
FROM rooms LEFT JOIN stays ON rooms.id=stays.room AND departure IS NULL
GROUP BY rooms.id;
-- statement
CREATE INDEX IF NOT EXISTS active_room ON stays(room) WHERE departure IS NULL;
-- statement
CREATE TRIGGER IF NOT EXISTS capacity_on_insert
BEFORE INSERT ON stays
WHEN NEW.departure IS NULL AND
    (SELECT count(*) FROM stays WHERE room = NEW.room AND departure IS NULL)
    >= (SELECT capacity FROM rooms WHERE id = NEW.room)
BEGIN
    SELECT RAISE(ABORT, 'Room is full');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS capacity_on_update
BEFORE UPDATE OF room, departure ON stays
WHEN NEW.departure IS NULL AND
    (SELECT count(*) FROM stays WHERE room = NEW.room AND departure IS NULL AND id <> OLD.id)
    >= (SELECT capacity FROM rooms WHERE id = NEW.room)
BEGIN
    SELECT RAISE(ABORT, 'Room is full');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS capacity_on_resize
BEFORE UPDATE OF capacity ON rooms
WHEN NEW.capacity < (SELECT count(*) FROM stays WHERE room = OLD.id AND departure IS NULL)
BEGIN
    SELECT RAISE(ABORT, 'Capacity below occupancy');
END;
-- statement
CREATE TABLE IF NOT EXISTS positions (
    id INTEGER PRIMARY KEY,
    title TEXT NOT NULL UNIQUE COLLATE NOCASE CHECK(length(trim(title)) > 0)
);
-- statement
INSERT OR IGNORE INTO positions(title) VALUES
    ('Administrator'), ('Security officer'), ('Accountant'), ('Technician');
-- statement
CREATE TABLE IF NOT EXISTS staff (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL CHECK(length(trim(name)) > 0),
    position_id INTEGER NOT NULL REFERENCES positions(id),
    phone TEXT NOT NULL DEFAULT '',
    email TEXT NOT NULL DEFAULT ''
);
-- statement
CREATE TABLE IF NOT EXISTS incidents (
    id INTEGER PRIMARY KEY,
    resident_id INTEGER NOT NULL REFERENCES residents(id),
    staff_id INTEGER NOT NULL REFERENCES staff(id),
    occurred TEXT NOT NULL CHECK(date(occurred) IS NOT NULL AND date(occurred) = occurred),
    category TEXT NOT NULL CHECK(category IN ('Noise','Smoking','Littering','Damage','Other')),
    details TEXT NOT NULL CHECK(length(trim(details)) > 0),
    status TEXT NOT NULL CHECK(status IN ('Open','In review','Resolved'))
);
-- statement
CREATE TRIGGER IF NOT EXISTS validate_rooms_insert
BEFORE INSERT ON rooms
WHEN typeof(NEW.capacity) <> 'integer' OR NEW.capacity <= 0
BEGIN
    SELECT RAISE(ABORT, 'Capacity must be a positive integer');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS validate_rooms_update
BEFORE UPDATE OF capacity ON rooms
WHEN typeof(NEW.capacity) <> 'integer' OR NEW.capacity <= 0
BEGIN
    SELECT RAISE(ABORT, 'Capacity must be a positive integer');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS validate_payments_insert
BEFORE INSERT ON payments
WHEN typeof(NEW.cents) <> 'integer' OR NEW.cents <= 0
    OR date(NEW.paid, '+0 days') IS NOT NEW.paid
BEGIN
    SELECT RAISE(ABORT, 'Use positive integer cents and a valid payment date');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS validate_payments_update
BEFORE UPDATE OF cents, paid ON payments
WHEN typeof(NEW.cents) <> 'integer' OR NEW.cents <= 0
    OR date(NEW.paid, '+0 days') IS NOT NEW.paid
BEGIN
    SELECT RAISE(ABORT, 'Use positive integer cents and a valid payment date');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS validate_stays_insert
BEFORE INSERT ON stays
WHEN date(NEW.arrival, '+0 days') IS NOT NEW.arrival
    OR (NEW.departure IS NOT NULL AND date(NEW.departure, '+0 days') IS NOT NEW.departure)
BEGIN
    SELECT RAISE(ABORT, 'Invalid stay date');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS validate_stays_update
BEFORE UPDATE OF arrival, departure ON stays
WHEN date(NEW.arrival, '+0 days') IS NOT NEW.arrival
    OR (NEW.departure IS NOT NULL AND date(NEW.departure, '+0 days') IS NOT NEW.departure)
BEGIN
    SELECT RAISE(ABORT, 'Invalid stay date');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS validate_incidents_insert
BEFORE INSERT ON incidents
WHEN date(NEW.occurred, '+0 days') IS NOT NEW.occurred
    OR NEW.occurred > date('now','localtime')
BEGIN
    SELECT RAISE(ABORT, 'Use a valid incident date no later than today');
END;
-- statement
CREATE TRIGGER IF NOT EXISTS validate_incidents_update
BEFORE UPDATE OF occurred ON incidents
WHEN date(NEW.occurred, '+0 days') IS NOT NEW.occurred
    OR NEW.occurred > date('now','localtime')
BEGIN
    SELECT RAISE(ABORT, 'Use a valid incident date no later than today');
END;
