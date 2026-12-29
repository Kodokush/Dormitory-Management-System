#include "storage.h"
#include <QtSql>

QSqlQuery run(const QString &sql, QVariantList values)
{
    QSqlQuery q;
    if (!q.prepare(sql))
        throw q.lastError().text();
    for (const auto &v : values)
        q.addBindValue(v);
    if (!q.exec())
        throw q.lastError().text();
    return q;
}

void openStorage(bool demo)
{
    auto db = QSqlDatabase::addDatabase("QSQLITE");
    if (demo)
        db.setDatabaseName(":memory:");
    else
    {
        auto folder = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (folder.isEmpty() || !QDir().mkpath(folder))
            throw QString("Cannot create the data directory.");
        db.setDatabaseName(folder + "/dormitory.sqlite");
    }
    if (!db.open())
        throw db.lastError().text();
    initializeSchema();
    if (demo)
        resetDemo();
}

void initializeSchema()
{
    auto applyScript = [](const QString &path) {
        QFile schema(path);
        if (!schema.open(QIODevice::ReadOnly))
            throw schema.errorString();
        for (auto sql : QString::fromUtf8(schema.readAll()).split("-- statement"))
            if (!sql.trimmed().isEmpty())
                run(sql);
    };
    // SQLite ignores changes to foreign_keys inside a transaction.
    run("PRAGMA foreign_keys = ON");
    auto db = QSqlDatabase::database();
    if (!db.transaction())
        throw db.lastError().text();
    try
    {
        auto version = run("PRAGMA user_version");
        if (!version.next())
            throw QString("Cannot read the database version.");
        int current = version.value(0).toInt();
        version.finish();
        if (current < 0 || current > 8)
            throw QString(
                "Unsupported database version. Open this file with a compatible version of Dormitory Manager.");
        if (current == 0)
        {
            // Version 1 adds validation triggers without rewriting existing records.
            applyScript(":/schema.sql");
            run("PRAGMA user_version = 1");
        }
        if (current < 2)
        {
            run("CREATE TABLE IF NOT EXISTS resident_contacts ("
                "resident INTEGER PRIMARY KEY REFERENCES residents(id) ON DELETE CASCADE,"
                "phone TEXT NOT NULL DEFAULT '',email TEXT NOT NULL DEFAULT '')");
            run("PRAGMA user_version = 2");
        }
        if (current < 3)
        {
            applyScript(":/rooms-v3.sql");
            run("PRAGMA user_version = 3");
        }
        if (current < 4)
        {
            applyScript(":/payments-v4.sql");
            run("PRAGMA user_version = 4");
        }
        if (current < 5)
        {
            applyScript(":/rent-v5.sql");
            run("PRAGMA user_version = 5");
        }
        if (current < 6)
        {
            applyScript(":/audit-v6.sql");
            run("PRAGMA user_version = 6");
        }
        if (current < 7)
        {
            applyScript(":/dates-v7.sql");
            run("PRAGMA user_version = 7");
        }
        if (current < 8)
        {
            applyScript(":/archive-v8.sql");
            run("PRAGMA user_version = 8");
        }
        if (!db.commit())
            throw db.lastError().text();
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
}

void resetDemo()
{
    auto db = QSqlDatabase::database();
    if (db.databaseName() != ":memory:")
        throw QString("Reset is only available in demo mode.");
    if (!db.transaction())
        throw db.lastError().text();
    try
    {
        for (auto table :
             {"archive", "audit_log", "assignments", "incidents", "staff", "payments", "stays", "rooms", "residents"})
            run(QString("DELETE FROM ") + table);
        run("INSERT INTO rooms(number,capacity) VALUES ('A-101',2),('A-102',1),('B-201',3),('B-202',2)");
        run("INSERT INTO residents(name) VALUES ('Alex Winter'),('Mina Park'),('Sam Rivera'),('Lea Sommer'),('Noah "
            "Bell')");
        run("INSERT INTO room_settings(room,floor) VALUES (1,'1'),(2,'1'),(3,'2'),(4,'2')");
        run("INSERT INTO resident_contacts(resident,email) VALUES(1,'alex@example.org'),(2,'mina@example.org')");
        run("INSERT INTO stays(resident,room,arrival,departure) VALUES(5,2,date('now','localtime','start of month','-5 "
            "month'),date('now','localtime','start of month'))");
        run("INSERT INTO stays(resident,room,arrival) SELECT id,id,date('now','localtime','start of month') FROM "
            "residents WHERE id<=3 ORDER BY id");
        run("INSERT INTO rent_rates(room,effective,cents) SELECT id,strftime('%Y-%m','now','localtime','start of "
            "month','-5 month'),"
            "CASE id WHEN 1 THEN 32000 WHEN 2 THEN 40000 ELSE 35000 END FROM rooms");
        run("INSERT INTO rent_rates(resident,effective,cents) VALUES(3,strftime('%Y-%m','now','localtime'),33000)");
        run("INSERT INTO payments(resident,cents) VALUES(1,32000),(2,41050),(3,29500)");
        // Five earlier receipts for the completed stay, oldest first.
        int offset = -5;
        for (int cents : {40000, 30000, 40000, 25000, 40000})
            run("INSERT INTO payments(resident,cents,paid) VALUES(5,?,date('now','localtime','start of month',?))",
                {cents, QString::number(offset++) + " months"});
        run("INSERT INTO payment_versions(payment,revision,method,purpose,period,reason) "
            "SELECT id,0,CASE WHEN id=2 THEN 'Cash' ELSE 'Bank transfer' END,'Rent',substr(paid,1,7),'' FROM payments");
        run("INSERT INTO staff(name,position_id,email) SELECT 'Eva Becker',id,'eva@example.org' FROM positions WHERE "
            "title='Administrator'");
        run("INSERT INTO staff(name,position_id,email) SELECT 'Jonas Meyer',id,'jonas@example.org' FROM positions "
            "WHERE title='Technician'");
        run("INSERT INTO staff(name,position_id,email) SELECT 'Kim Novak',id,'kim@example.org' FROM positions WHERE "
            "title='Security officer'");
        run("INSERT INTO assignments(stay,staff_id) SELECT id,1 FROM stays");
        run("INSERT INTO assignments(payment,staff_id) SELECT id,1 FROM payments");
        run("INSERT INTO audit_log(actor,role,action,entity,record_id,responsible,details) "
            "VALUES('Demo','Administrator','Loaded sample data','Demo',1,'','Fictional records')");
        run("INSERT INTO incidents(resident_id,staff_id,occurred,category,details,status) VALUES "
            "(1,3,date('now','localtime'),'Noise','Loud music in the common room after quiet hours.','Open'),"
            "(2,2,date('now','localtime','-2 days'),'Damage','Broken chair in the kitchen.','In review'),"
            "(3,1,date('now','localtime','-5 days'),'Littering','Waste removed from the hallway.','Resolved')");
        if (!db.commit())
            throw db.lastError().text();
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
}
