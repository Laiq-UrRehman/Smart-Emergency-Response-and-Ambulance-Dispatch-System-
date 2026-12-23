#include "common.h"
#include <climits>

struct AdjNode {
    int neighbor;
    int roadIndex;
    AdjNode* next;
};

// Each road has one record and two linked nodes, one at each endpoint.
static Road roads[MAX_ROADS];
static AdjNode nodes[MAX_ROADS][2];
static AdjNode* heads[MAX_LOCATIONS] = {};
static int locationCount = 0;
static int roadCount = 0;

void resetGraph()
{
    // Nodes live in the array above. Detach the lists and reuse their slots.
    for (int i = 0; i < locationCount; ++i)
        heads[i] = nullptr;
    locationCount = 0;
    roadCount = 0;
}

bool setLocationCount(int count)
{
    if (count < 1 || count > MAX_LOCATIONS)
        return false;

    resetGraph();
    locationCount = count;
    return true;
}

static bool validLocation(int location)
{
    return location >= 0 && location < locationCount;
}

static bool validCost(int minutes)
{
    return minutes >= 0 && minutes <= MAX_ROAD_TIME;
}

static Road* findRoad(int from, int to)
{
    if (!validLocation(from) || !validLocation(to))
        return nullptr;

    for (AdjNode* node = heads[from]; node != nullptr; node = node->next) {
        if (node->neighbor == to)
            return &roads[node->roadIndex];
    }
    return nullptr;
}

bool addRoad(const Road& road)
{
    int from = road.from;
    int to = road.to;
    if (!validLocation(from) || !validLocation(to) || from == to)
        return false;
    if (roadCount >= MAX_ROADS || !validCost(road.minutes) || findRoad(from, to))
        return false;

    // Insert at both list heads. A reversed duplicate is now detectable too.
    roads[roadCount] = road;
    nodes[roadCount][0] = {to, roadCount, heads[from]};
    nodes[roadCount][1] = {from, roadCount, heads[to]};
    heads[from] = &nodes[roadCount][0];
    heads[to] = &nodes[roadCount][1];
    ++roadCount;
    return true;
}

bool setRoadBlocked(int from, int to, bool blocked)
{
    Road* road = findRoad(from, to);
    if (road == nullptr)
        return false;
    road->blocked = blocked;
    return true;
}

bool setRoadCost(int from, int to, int minutes)
{
    Road* road = findRoad(from, to);
    if (road == nullptr || !validCost(minutes))
        return false;
    road->minutes = minutes;
    return true;
}

struct HeapEntry {
    int location;
    int minutes;
};

static bool comesBefore(const HeapEntry& a, const HeapEntry& b)
{
    if (a.minutes != b.minutes)
        return a.minutes < b.minutes;
    return a.location < b.location;
}

struct MinHeap {
    // One start entry plus at most one improvement per undirected road.
    HeapEntry entries[MAX_ROADS + 1];
    int size = 0;

    void swapEntries(int a, int b)
    {
        HeapEntry temp = entries[a];
        entries[a] = entries[b];
        entries[b] = temp;
    }

    void siftUp(int index)
    {
        while (index > 0) {
            int parent = (index - 1) / 2;
            if (!comesBefore(entries[index], entries[parent]))
                break;
            swapEntries(index, parent);
            index = parent;
        }
    }

    void siftDown(int index)
    {
        while (2 * index + 1 < size) {
            int child = 2 * index + 1;
            int right = child + 1;
            if (right < size && comesBefore(entries[right], entries[child]))
                child = right;

            if (!comesBefore(entries[child], entries[index]))
                break;
            swapEntries(index, child);
            index = child;
        }
    }

    bool insert(int location, int minutes)
    {
        if (size >= MAX_ROADS + 1)
            return false;
        entries[size] = {location, minutes};
        ++size;
        siftUp(size - 1);
        return true;
    }

    bool removeMin(HeapEntry& result)
    {
        if (size == 0)
            return false;
        result = entries[0];
        --size;
        if (size > 0) {
            entries[0] = entries[size];
            siftDown(0);
        }
        return true;
    }
};

bool shortestPath(int from, int to, Route& route)
{
    route = Route();
    if (!validLocation(from) || !validLocation(to))
        return false;

    int distance[MAX_LOCATIONS];
    int previous[MAX_LOCATIONS];
    for (int i = 0; i < locationCount; ++i) {
        distance[i] = NONE;
        previous[i] = NONE;
    }

    MinHeap heap;
    distance[from] = 0;
    if (!heap.insert(from, 0))
        return false;

    HeapEntry current;
    while (heap.removeMin(current)) {
        int u = current.location;
        if (current.minutes != distance[u])
            continue;  // A faster entry for this location was already processed.
        if (u == to)
            break;     // With nonnegative costs, this time is final.

        for (AdjNode* node = heads[u]; node != nullptr; node = node->next) {
            const Road& road = roads[node->roadIndex];
            if (road.blocked)
                continue;

            int v = node->neighbor;
            long long candidate = static_cast<long long>(distance[u]) + road.minutes;
            if (candidate > INT_MAX)
                continue;
            // Keep the first predecessor on a tie, even on zero-minute roads.
            if (distance[v] != NONE && candidate >= distance[v])
                continue;

            distance[v] = static_cast<int>(candidate);
            previous[v] = u;
            if (!heap.insert(v, distance[v]))
                return false;
        }
    }

    if (distance[to] == NONE)
        return false;

    // Follow predecessors back to the source, then copy in travel order.
    int backwards[MAX_LOCATIONS];
    int length = 0;
    for (int v = to; v != NONE; v = previous[v]) {
        if (length >= locationCount)
            return false;
        backwards[length++] = v;
    }

    route.minutes = distance[to];
    route.length = length;
    for (int i = 0; i < length; ++i)
        route.locations[i] = backwards[length - 1 - i];
    return true;
}
