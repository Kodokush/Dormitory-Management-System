CREATE TABLE IF NOT EXISTS payment_dates (
    payment INTEGER NOT NULL,
    revision INTEGER NOT NULL CHECK(revision > 0),
    paid TEXT NOT NULL CHECK(date(paid,'+0 days') IS paid),
    PRIMARY KEY(payment,revision),
    FOREIGN KEY(payment,revision) REFERENCES payment_versions(payment,revision) ON DELETE CASCADE
);
-- statement
DROP VIEW IF EXISTS current_payments;
-- statement

CREATE VIEW IF NOT EXISTS current_payments AS
SELECT p.id,p.resident,coalesce(d.paid,p.paid) AS paid,coalesce(v.cents,p.cents) AS cents,
       coalesce(v.method,'Unspecified') AS method,coalesce(v.purpose,'Unspecified') AS purpose,
       coalesce(v.period,'') AS period,coalesce(v.revision,0) AS revision
FROM payments p LEFT JOIN payment_versions v ON v.payment=p.id AND
    v.revision=(SELECT max(revision) FROM payment_versions WHERE payment=p.id)
LEFT JOIN payment_dates d ON d.payment=p.id AND d.revision=v.revision;
