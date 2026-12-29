#pragma once
#include <QString>
#include <optional>

// An absent snapshot means insert. An update always needs the original fields.
template <class T> struct Original
{
    int id;
    T value;
};
struct EditConflict
{
};
struct Room
{
    QString number;
    int capacity;
};

class DirectoryRepository
{
  public:
    virtual ~DirectoryRepository() = default;
    virtual void storeResident(const QString &name, const std::optional<Original<QString>> &original) = 0;
    virtual void storeRoom(const Room &room, const std::optional<Original<Room>> &original) = 0;
};

class SqlDirectoryRepository final : public DirectoryRepository
{
  public:
    void storeResident(const QString &name, const std::optional<Original<QString>> &original) override;
    void storeRoom(const Room &room, const std::optional<Original<Room>> &original) override;
    static QString roomsQuery();
    static QString residentsQuery();
};
