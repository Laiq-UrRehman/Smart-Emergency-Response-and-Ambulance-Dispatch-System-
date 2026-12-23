#include "common.h"

// Keep one road record per pair. Both future adjacency nodes can use its index.
static Road roads[MAX_ROADS];
static int locationCount = 0;

void resetGraph()
{
    locationCount = 0;
    for (int i = 0; i < MAX_ROADS; ++i)
        roads[i] = Road();
    // TODO: release linked adjacency nodes when they are introduced.
}

bool setLocationCount(int /*count*/)
{
    // TODO: accept 1..MAX_LOCATIONS and initialize the list heads.
    return false;
}

bool addRoad(const Road& /*road*/)
{
    // TODO: validate bounds and link both directions to the same road.
    return false;
}

bool setRoadBlocked(int /*from*/, int /*to*/, bool /*blocked*/)
{
    // TODO: block or reopen an existing road.
    return false;
}

bool setRoadCost(int /*from*/, int /*to*/, int /*minutes*/)
{
    // TODO: validate and change a road's cost without reopening it.
    return false;
}

bool shortestPath(int /*from*/, int /*to*/, Route& route)
{
    // TODO: confirm Dijkstra with the instructor, then build a min-heap and reconstruct the path.
    route = Route();
    return false;
}
