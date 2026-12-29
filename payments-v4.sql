CREATE TABLE IF NOT EXISTS payment_versions (
    payment INTEGER NOT NULL REFERENCES payments(id) ON DELETE CASCADE,
    revision INTEGER NOT NULL CHECK(typeof(revision)='integer' AND revision>=0),
    cents INTEGER,
    method TEXT NOT NULL CHECK(method IN ('Unspecified','Bank transfer','Cash','Card','Other')),
    purpose TEXT NOT NULL CHECK(purpose IN ('Unspecified','Rent','Deposit','Utilities','Other')),
    period TEXT NOT NULL CHECK(period='' OR
        (length(period)=7 AND period GLOB '[0-9][0-9][0-9][0-9]-[0-9][0-9]'
         AND substr(period,1,4)<>'0000' AND substr(period,6,2) BETWEEN '01' AND '12')),
    reason TEXT NOT NULL,
    created TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY(payment,revision),
    CHECK((revision=0 AND cents IS NULL AND reason='') OR
          (revision>0 AND typeof(cents)='integer' AND cents>0 AND length(trim(reason)) BETWEEN 1 AND 300))
);
-- statement
CREATE VIEW IF NOT EXISTS current_payments AS
SELECT p.id,p.resident,p.paid,coalesce(v.cents,p.cents) AS cents,
       coalesce(v.method,'Unspecified') AS method,coalesce(v.purpose,'Unspecified') AS purpose,
       coalesce(v.period,'') AS period,coalesce(v.revision,0) AS revision
FROM payments p LEFT JOIN payment_versions v ON v.payment=p.id AND
    v.revision=(SELECT max(revision) FROM payment_versions WHERE payment=p.id);
