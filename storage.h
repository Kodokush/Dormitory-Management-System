#pragma once
#include <QSqlQuery>
#include <QVariant>
QSqlQuery run(const QString &sql, QVariantList values = {});
void openStorage(bool demo);
void resetDemo();
void initializeSchema();

template <class Action> void writeTransaction(Action action)
{
    run("BEGIN IMMEDIATE");
    try
    {
        action();
        run("COMMIT");
    }
    catch (...)
    {
        run("ROLLBACK");
        throw;
    }
}

// SAVEPOINT works both on its own and inside a move or profile transaction.
template <class Action> void writeSavepoint(Action action)
{
    run("SAVEPOINT audited_write");
    try
    {
        action();
        run("RELEASE audited_write");
    }
    catch (...)
    {
        run("ROLLBACK TO audited_write");
        run("RELEASE audited_write");
        throw;
    }
}
