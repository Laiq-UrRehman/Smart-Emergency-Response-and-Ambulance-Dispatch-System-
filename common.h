#ifndef AMBULANCE_COMMON_H
#define AMBULANCE_COMMON_H

#include <string>

// IDs are positive within each record type. Locations and array slots start at 0.
const int NONE = -1;                 // Missing ID, index, time or count
const int MAX_LOCATIONS = 64;
const int MAX_ROADS = 512;           // Undirected roads, stored once per pair
const int MAX_EMERGENCIES = 1000;
const int MAX_AMBULANCES = 64;
const int MAX_HOSPITALS = 32;
const int MAX_EVENTS = 5000;         // External events only
const int MAX_EVENT_TIME = 100000;   // Simulated minutes, inclusive
const int MAX_ROAD_TIME = 1000;
const long long NO_KEY = -100001LL; // Below every valid priority, even negative ones

enum Capability { NO_CAPABILITY, BASIC, ADVANCED };
enum Strategy { PRIORITY, FCFS };
enum EmergencyStatus { UNSET, PENDING, ASSIGNED, ON_BOARD, DELIVERED };
enum DispatchResult {
    NOT_IMPLEMENTED, DISPATCHED, NOT_PENDING, NO_CAPABLE_UNIT,
    NO_FREE_UNIT, NO_PATIENT_ROUTE, NO_FREE_BED, NO_HOSPITAL_ROUTE
};
enum EventType {
    NO_EVENT, ARRIVE, SEVERITY, OFFLINE, ONLINE, BLOCK, REOPEN, COST,
    FREE_BEDS, SET_CAPACITY
};

struct Road {
    int from = NONE;
    int to = NONE;
    int minutes = NONE;
    bool blocked = false;
};

struct Route {
    int minutes = NONE;
    int length = 0;                  // Number of locations, including both ends
    int locations[MAX_LOCATIONS] = {};
};

struct Emergency {
    int id = NONE;
    int location = NONE;
    int severity = NONE;             // 1 through 5
    Capability required = NO_CAPABILITY;
    EmergencyStatus status = UNSET;
    int arrivalTime = NONE;
    int firstAssignedAt = NONE;      // Keep this even if the case returns to pending
    int pickedUpAt = NONE;
    int deliveredAt = NONE;
};

struct Ambulance {
    int id = NONE;
    int location = NONE;             // Last location reached
    Capability capability = NO_CAPABILITY;
    bool inService = false;          // A free unit must also have no assignment
};

struct Hospital {
    int id = NONE;
    int location = NONE;
    int capacity = 0;
    int occupied = 0;
    int reserved = 0;                // Free beds = capacity - occupied - reserved
};

// One slot per ambulance, at the same array index. NONE means no active job.
struct Assignment {
    int emergencyId = NONE;
    int hospitalId = NONE;
    Route toPatient;
    Route toHospital;
    int nextStop = NONE;             // Index on the current leg
    int nextTime = NONE;             // Next waypoint, pickup or delivery
};

struct Event {
    int time = NONE;
    EventType type = NO_EVENT;
    int id = NONE;                   // Emergency, ambulance or hospital ID
    int location = NONE;             // Patient location or first road endpoint
    int otherLocation = NONE;        // Second road endpoint
    int value = NONE;                // Severity, road minutes or beds
    Capability required = NO_CAPABILITY;
};

// Raw totals for one run. Only use these if runSimulation returns true.
struct Metrics {
    int arrivals = 0;
    int assigned = 0;                // Distinct cases ever assigned
    int reached = 0;
    int delivered = 0;
    int pending = 0;
    long long totalWait = 0;
    int maxWait = NONE;
    long long totalResponse = 0;
    long long decisionMicros = 0;
    int decisionCount = 0;
    int endMinute = 0;
    int skipped = 0;
};

// Mutations return true only on success. Lookups are read-only and can fail.
// Member 1 - graph.cpp
void resetGraph();
bool setLocationCount(int count);
bool addRoad(const Road& road);
bool setRoadBlocked(int from, int to, bool blocked);
bool setRoadCost(int from, int to, int minutes);
bool shortestPath(int from, int to, Route& route); // false gives an empty route

// Member 2 - emergency.cpp
void resetEmergencies();             // Includes both ID indexes
bool addEmergency(const Emergency& emergency);
bool updateSeverity(int id, int severity);
bool setEmergencyStatus(int id, EmergencyStatus status, int now);
const Emergency* findEmergency(int id);
const Emergency* emergencyAt(int index); // Packed records for end-of-run metrics
long long priorityKey(const Emergency& emergency);
// Non-destructive snapshot. Return count or NONE on error / insufficient space.
int pendingInOrder(Strategy strategy, int ids[], int capacity);
bool registerAmbulanceId(int id, int index);
int findAmbulanceIndex(int id);

// Member 3 - dispatch.cpp
void resetDispatch();
bool addAmbulance(const Ambulance& ambulance);
bool addHospital(const Hospital& hospital);
const Ambulance* ambulanceAt(int index);
const Hospital* hospitalAt(int index);
const Hospital* findHospital(int id);
DispatchResult tryDispatch(int emergencyId, int now);
bool setAmbulanceInService(int id, bool inService, int now);
bool freeBeds(int hospitalId, int count);
bool setHospitalCapacity(int hospitalId, int capacity);
bool replanAfterRoadChange(int from, int to, int now);
int nextTransitionTime();            // Earliest absolute minute or NONE
bool processDueTransitions(int now);

// Member 4 - simulation.cpp
void resetSimulation();             // Reset the clock, FIFO and all three stores
bool loadScenario(const char* path);
bool enqueueEvent(const Event& event);
bool peekEvent(Event& event);
bool dequeueEvent(Event& event);
bool applyEvent(const Event& event); // True for applied events and logged skips.
bool runSimulation(const char* path, Strategy strategy, Metrics& results, bool detailed = true);

// Shared console layout for the simulation and dispatch modules.
const int REPORT_WIDTH = 78;
std::string locationName(int location);
std::string hospitalName(int id);
void printEvent(int minute, const char* action, int caseId, const std::string& details);
void printDetail(const std::string& details);

#endif
