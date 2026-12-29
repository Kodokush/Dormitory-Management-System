#pragma once
#include <QString>

namespace ActivityQueries
{
enum StayScope
{
    All,
    Active,
    Completed
};
QString stays();
QString incidents();
QString residents();
} // namespace ActivityQueries
