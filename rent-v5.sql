CREATE TABLE IF NOT EXISTS rent_rates (
    id INTEGER PRIMARY KEY,
    room INTEGER REFERENCES rooms ON DELETE CASCADE,
    resident INTEGER REFERENCES residents ON DELETE CASCADE,
    effective TEXT NOT NULL CHECK(length(effective)=7 AND effective GLOB '[0-9][0-9][0-9][0-9]-[0-9][0-9]'
        AND substr(effective,1,4)<>'0000' AND substr(effective,6,2) BETWEEN '01' AND '12'),
    cents INTEGER CHECK(typeof(cents)='integer' AND cents BETWEEN 0 AND 100000000
                        OR (resident IS NOT NULL AND cents IS NULL)),
    created TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CHECK((room IS NULL) <> (resident IS NULL))
);
-- statement
CREATE INDEX IF NOT EXISTS room_rate_history ON rent_rates(room,effective,id);
-- statement
CREATE INDEX IF NOT EXISTS resident_rate_history ON rent_rates(resident,effective,id);
