CREATE TABLE IF NOT EXISTS assignments (
    id INTEGER PRIMARY KEY,
    stay INTEGER UNIQUE REFERENCES stays(id) ON DELETE CASCADE,
    payment INTEGER UNIQUE REFERENCES payments(id) ON DELETE CASCADE,
    staff_id INTEGER NOT NULL REFERENCES staff(id) ON DELETE CASCADE,
    CHECK((stay IS NULL) <> (payment IS NULL))
);
-- statement
CREATE TABLE IF NOT EXISTS audit_log (
    id INTEGER PRIMARY KEY,
    recorded TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    actor TEXT NOT NULL,
    role TEXT NOT NULL,
    action TEXT NOT NULL,
    entity TEXT NOT NULL,
    record_id INTEGER NOT NULL,
    responsible TEXT NOT NULL,
    details TEXT NOT NULL
);
