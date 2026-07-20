#pragma once

#include <QString>

struct RoutePoint
{
    int stationId = -1;
    QString stationName;
    QString uniqueId;
};

enum class RoutePointRole
{
    Start,
    Via,
    End
};

struct RoutePointStationOption
{
    int stationId = -1;
    QString displayText;
};
