// Member 4: event queue, loading, simulation and results
#include "common.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

// global variables
static int currentTime = 0;
static Event events[MAX_EVENTS];      // event queue
static int head = 0;                  // front of queue
static int eventCount = 0;
static int lastQueuedTime = 0;        // events must be in time order

static long long decisionNanos = 0;
static int decisionCount = 0;

static int pendingIds[MAX_EMERGENCIES];
static DispatchResult lastReason[MAX_EMERGENCIES];

typedef std::chrono::steady_clock Timer;

static std::ostringstream trace;
static std::streambuf* console;

static Timer::time_point beginDecision()
{
    console = std::cout.rdbuf(trace.rdbuf());
    return Timer::now();
}

static void endDecision(Timer::time_point start, bool count = true)
{
    Timer::time_point finish = Timer::now();
    std::cout.rdbuf(console);
    if (count) {
        decisionNanos += std::chrono::duration_cast<std::chrono::nanoseconds>(
                             finish - start).count();
        ++decisionCount;
    }
    std::cout << trace.str();
    trace.str("");
}

// circular queue, add and remove are O(1)
static bool isEmpty() { return eventCount == 0; }

static void clearQueue()
{
    head = 0;
    eventCount = 0;
    lastQueuedTime = 0;
    for (int i = 0; i < MAX_EVENTS; ++i)
        events[i] = Event();
}

bool enqueueEvent(const Event& event)
{
    if (eventCount == MAX_EVENTS || event.type == NO_EVENT ||
        event.time < lastQueuedTime || event.time > MAX_EVENT_TIME)
        return false;
    events[(head + eventCount) % MAX_EVENTS] = event;
    ++eventCount;
    lastQueuedTime = event.time;
    return true;
}

bool peekEvent(Event& event)
{
    if (isEmpty()) {
        event = Event();
        return false;
    }
    event = events[head];
    return true;
}

bool dequeueEvent(Event& event)
{
    if (!peekEvent(event))
        return false;
    head = (head + 1) % MAX_EVENTS;
    --eventCount;
    return true;
}

void resetSimulation()
{
    currentTime = 0;
    clearQueue();
    decisionNanos = 0;
    decisionCount = 0;
    for (int i = 0; i < MAX_EMERGENCIES; ++i)
        lastReason[i] = NOT_IMPLEMENTED;
    resetGraph();
    resetEmergencies();
    resetDispatch();
}

// reading the scenario file
// only accepts digits
static bool toInt(const std::string& text, int& value)
{
    if (text.empty() || text.size() > 6)
        return false;
    value = 0;
    for (std::string::size_type i = 0; i < text.size(); ++i) {
        if (text[i] < '0' || text[i] > '9')
            return false;
        value = value * 10 + (text[i] - '0');
    }
    return true;
}

static bool toCapability(const std::string& text, Capability& capability)
{
    if (text == "BASIC")
        capability = BASIC;
    else if (text == "ADVANCED")
        capability = ADVANCED;
    else
        return false;
    return true;
}

static bool isLocation(int location, int locations)
{
    return location >= 0 && location < locations;
}

// reads an AT line
static bool parseEvent(const std::string word[], int words, int locations,
                       Event& e)
{
    e = Event();
    if (words < 4 || !toInt(word[1], e.time) || e.time > MAX_EVENT_TIME)
        return false;
    const std::string& type = word[2];

    if (type == "ARRIVE") {
        e.type = ARRIVE;
        return words == 7 && toInt(word[3], e.id) && e.id > 0 &&
               toInt(word[4], e.location) && isLocation(e.location, locations) &&
               toInt(word[5], e.value) && e.value >= 1 && e.value <= 5 &&
               toCapability(word[6], e.required);
    }
    if (type == "SEVERITY") {
        e.type = SEVERITY;
        return words == 5 && toInt(word[3], e.id) && e.id > 0 &&
               toInt(word[4], e.value) && e.value >= 1 && e.value <= 5;
    }
    if (type == "OFFLINE" || type == "ONLINE") {
        e.type = (type == "OFFLINE") ? OFFLINE : ONLINE;
        return words == 4 && toInt(word[3], e.id) && e.id > 0;
    }
    if (type == "BLOCK" || type == "REOPEN" || type == "COST") {
        e.type = (type == "BLOCK") ? BLOCK : (type == "REOPEN") ? REOPEN : COST;
        int needed = (e.type == COST) ? 6 : 5;
        if (words != needed || !toInt(word[3], e.location) ||
            !toInt(word[4], e.otherLocation) ||
            !isLocation(e.location, locations) ||
            !isLocation(e.otherLocation, locations) ||
            e.location == e.otherLocation)
            return false;
        return e.type != COST ||
               (toInt(word[5], e.value) && e.value <= MAX_ROAD_TIME);
    }
    if (type == "FREE_BEDS" || type == "SET_CAPACITY") {
        e.type = (type == "FREE_BEDS") ? FREE_BEDS : SET_CAPACITY;
        if (words != 5 || !toInt(word[3], e.id) || e.id <= 0 ||
            !toInt(word[4], e.value))
            return false;
        return e.type == SET_CAPACITY || e.value > 0;
    }
    return false;
}

static bool loadError(int line, const char* message)
{
    std::cerr << "Scenario error";
    if (line > 0)
        std::cerr << " on line " << line;
    std::cerr << ": " << message << '\n';
    resetSimulation();                 // clear half loaded data
    return false;
}

bool loadScenario(const char* path)
{
    resetSimulation();
    if (path == nullptr)
        return loadError(0, "no file name");
    std::ifstream file(path);
    if (!file)
        return loadError(0, "cannot open file");

    const int MAX_WORDS = 8;
    std::string text;
    int line = 0;
    int locations = 0;                 // 0 = not read yet
    bool eventsStarted = false;

    while (std::getline(file, text)) {
        ++line;
        if (line == 1 && text.compare(0, 3, "\xEF\xBB\xBF") == 0)
            text.erase(0, 3);          // hidden mark some editors add

        std::istringstream in(text);
        std::string word[MAX_WORDS];
        int words = 0;
        while (words < MAX_WORDS && in >> word[words])
            ++words;
        if (words == 0 || word[0][0] == '#')
            continue;
        if (words == MAX_WORDS)
            return loadError(line, "too many fields");

        if (word[0] == "LOCATIONS") {
            if (locations != 0 || words != 2 || !toInt(word[1], locations) ||
                !setLocationCount(locations))
                return loadError(line, "bad or repeated LOCATIONS");
            continue;
        }
        if (locations == 0)
            return loadError(line, "LOCATIONS must come first");

        if (word[0] == "AT") {
            Event e;
            if (!parseEvent(word, words, locations, e))
                return loadError(line, "invalid event");
            if (!enqueueEvent(e))
                return loadError(line, "event out of time order or queue full");
            eventsStarted = true;
            continue;
        }
        if (eventsStarted)
            return loadError(line, "map/resource record after the first AT");

        if (word[0] == "ROAD") {
            Road road;
            if (words != 4 || !toInt(word[1], road.from) ||
                !toInt(word[2], road.to) || !toInt(word[3], road.minutes) ||
                !isLocation(road.from, locations) ||
                !isLocation(road.to, locations) || road.from == road.to ||
                road.minutes > MAX_ROAD_TIME || !addRoad(road))
                return loadError(line, "invalid or duplicate ROAD");
        } else if (word[0] == "AMBULANCE") {
            Ambulance unit;
            unit.inService = true;
            if (words != 4 || !toInt(word[1], unit.id) || unit.id <= 0 ||
                !toInt(word[2], unit.location) ||
                !isLocation(unit.location, locations) ||
                !toCapability(word[3], unit.capability) || !addAmbulance(unit))
                return loadError(line, "invalid or duplicate AMBULANCE");
        } else if (word[0] == "HOSPITAL") {
            Hospital h;
            if (words != 5 || !toInt(word[1], h.id) || h.id <= 0 ||
                !toInt(word[2], h.location) ||
                !isLocation(h.location, locations) ||
                !toInt(word[3], h.capacity) || !toInt(word[4], h.occupied) ||
                h.occupied > h.capacity || !addHospital(h))
                return loadError(line, "invalid or duplicate HOSPITAL");
        } else {
            return loadError(line, "unknown record");
        }
    }
    if (file.bad())
        return loadError(line, "read failure");
    if (locations == 0)
        return loadError(0, "missing LOCATIONS");
    return true;
}

// applying events
static const char* statusText(EmergencyStatus status)
{
    switch (status) {
    case PENDING:   return "PENDING";
    case ASSIGNED:  return "ASSIGNED";
    case ON_BOARD:  return "ON_BOARD";
    case DELIVERED: return "DELIVERED";
    default:        return "UNSET";
    }
}

static bool replan(const Event& e)
{
    std::cout << "t=" << e.time << "  Road " << e.location << " <-> " << e.otherLocation;
    if (e.type == COST)
        std::cout << " now takes " << e.value << " min\n";
    else
        std::cout << (e.type == BLOCK ? " blocked\n" : " reopened\n");
    Timer::time_point start = beginDecision();
    bool ok = replanAfterRoadChange(e.location, e.otherLocation, e.time);
    endDecision(start);
    return ok;
}

bool applyEvent(const Event& e)
{
    switch (e.type) {
    case ARRIVE: {
        Emergency call;
        call.id = e.id;
        call.location = e.location;
        call.severity = e.value;
        call.required = e.required;
        call.status = PENDING;
        call.arrivalTime = e.time;
        if (!addEmergency(call))
            return false;
        std::cout << "t=" << e.time << "  E" << e.id << " arrived at location "
                  << e.location << " | severity " << e.value << '\n';
        return true;
    }
    case SEVERITY: {
        // The same case can still be waiting in only one of the two runs.
        const Emergency* call = findEmergency(e.id);
        if (!call || e.value < 1 || e.value > 5)
            return false;
        if (call->status != PENDING) {
            std::cout << "t=" << e.time << "  Skipped SEVERITY " << e.value
                      << " for E" << e.id << " (" << statusText(call->status) << ")\n";
            return true;
        }
        if (!updateSeverity(e.id, e.value))
            return false;
        std::cout << "t=" << e.time << "  E" << e.id << " severity changed to " << e.value << '\n';
        return true;
    }
    case OFFLINE:
    case ONLINE: {
        Timer::time_point start = beginDecision();
        bool ok = setAmbulanceInService(e.id, e.type == ONLINE, e.time);
        endDecision(start);
        return ok;
    }
    case BLOCK:
    case REOPEN:
        return setRoadBlocked(e.location, e.otherLocation, e.type == BLOCK) &&
               replan(e);
    case COST:
        return setRoadCost(e.location, e.otherLocation, e.value) && replan(e);
    case FREE_BEDS: {
        const Hospital* hospital = findHospital(e.id);
        if (!hospital || e.value <= 0)
            return false;
        if (e.value > hospital->occupied) {
            std::cout << "t=" << e.time << "  Skipped FREE_BEDS " << e.value
                      << " for H" << e.id << " (occupied " << hospital->occupied << ")\n";
            return true;
        }
        if (!freeBeds(e.id, e.value))
            return false;
        std::cout << "t=" << e.time << "  H" << e.id << " freed " << e.value
                  << (e.value == 1 ? " bed\n" : " beds\n");
        return true;
    }
    case SET_CAPACITY: {
        const Hospital* hospital = findHospital(e.id);
        if (!hospital || e.value < 0)
            return false;
        if (e.value < hospital->occupied + hospital->reserved) {
            std::cout << "t=" << e.time << "  Skipped SET_CAPACITY " << e.value
                      << " for H" << e.id << " (occupied " << hospital->occupied
                      << ", reserved " << hospital->reserved << ")\n";
            return true;
        }
        if (!setHospitalCapacity(e.id, e.value))
            return false;
        std::cout << "t=" << e.time << "  H" << e.id << " capacity set to " << e.value << '\n';
        return true;
    }
    default:
        return false;
    }
}

// main simulation
static const char* reasonText(DispatchResult result)
{
    switch (result) {
    case DISPATCHED:        return "dispatched";
    case NOT_PENDING:       return "not pending";
    case NO_CAPABLE_UNIT:   return "no capable ambulance";
    case NO_FREE_UNIT:      return "no free ambulance";
    case NO_PATIENT_ROUTE:  return "no route to patient";
    case NO_FREE_BED:       return "no free hospital bed";
    case NO_HOSPITAL_ROUTE: return "no route to hospital";
    default:                return "not implemented";
    }
}

static bool settle(bool retryHeld = false)
{
    int next = nextTransitionTime();
    if (!retryHeld && (next == NONE || next > currentTime))
        return true;
    return processDueTransitions(currentTime);
}

static bool dispatchPending(Strategy strategy)
{
    for (int pass = 0; pass <= 2 * MAX_EMERGENCIES; ++pass) {
        Timer::time_point start = beginDecision();
        int count = pendingInOrder(strategy, pendingIds, MAX_EMERGENCIES);
        bool ok = count != NONE;
        bool progress = false;
        const Emergency* first = emergencyAt(0);
        for (int i = 0; i < count; ++i) {
            const Emergency* call = findEmergency(pendingIds[i]);
            if (!first || !call) {
                ok = false;
                break;
            }
            const auto slot = call - first;
            DispatchResult result = tryDispatch(call->id, currentTime);
            if (result == NOT_IMPLEMENTED || result == NOT_PENDING) {
                ok = false;
                break;
            }
            if (result == DISPATCHED)
                progress = true;
            else if (lastReason[slot] != result)
                std::cout << "t=" << currentTime << "  E" << call->id
                          << " pending: " << reasonText(result) << '\n';
            lastReason[slot] = result;
        }
        endDecision(start, count > 0);
        if (!ok)
            return false;
        if (!progress)
            return true;
        if (!settle(true))
            return false;
    }
    return false;
}

static void collectMetrics(Metrics& m)
{
    for (int i = 0; i < MAX_EMERGENCIES; ++i) {
        const Emergency* call = emergencyAt(i);
        if (call == nullptr)
            break;                     // no more cases
        ++m.arrivals;
        if (call->firstAssignedAt != NONE) {     // count each case once
            int wait = call->firstAssignedAt - call->arrivalTime;
            ++m.assigned;
            m.totalWait += wait;
            if (wait > m.maxWait)
                m.maxWait = wait;
        }
        if (call->pickedUpAt != NONE) {
            ++m.reached;
            m.totalResponse += call->pickedUpAt - call->arrivalTime;
        }
        if (call->deliveredAt != NONE)
            ++m.delivered;
        if (call->status == PENDING)
            ++m.pending;
    }
    m.decisionMicros = decisionNanos / 1000;
    m.decisionCount = decisionCount;
}

static void printMean(const char* label, long long total, int count,
                      const char* unit)
{
    std::cout << label << ": ";
    if (count == 0)
        std::cout << "N/A (0 samples)\n";
    else
        std::cout << static_cast<double>(total) / count << ' ' << unit
                  << " (" << total << " / " << count << ")\n";
}

static void printReport(Strategy strategy, const Metrics& m)
{
    std::cout << "\n--- " << (strategy == FCFS ? "FCFS" : "PRIORITY")
              << " results, clock ended at t=" << currentTime << " ---\n";
    std::cout << "Arrivals " << m.arrivals << ", assigned " << m.assigned
              << '/' << m.arrivals << ", picked up " << m.reached
              << ", delivered " << m.delivered << ", pending " << m.pending
              << '\n';
    printMean("Mean response", m.totalResponse, m.reached, "min");
    printMean("Mean wait", m.totalWait, m.assigned, "min");
    std::cout << "Max wait: ";
    if (m.assigned == 0)
        std::cout << "N/A\n";
    else
        std::cout << m.maxWait << " min\n";
    std::cout << "Decision/replanning total: " << m.decisionMicros << " us\n";
    printMean("Mean per timed operation", m.decisionMicros, m.decisionCount,
              "us");

    for (int i = 0; i < MAX_EMERGENCIES; ++i) {
        const Emergency* call = emergencyAt(i);
        if (call == nullptr)
            break;
        if (call->status == DELIVERED)
            continue;
        std::cout << "Unfinished E" << call->id << ": "
                  << statusText(call->status);
        if (call->status == PENDING) {
            std::cout << ", waited " << currentTime - call->arrivalTime
                      << " min";
            std::cout << ", " << reasonText(lastReason[i]);
        } else {
            std::cout << ", no further transition scheduled";
        }
        std::cout << '\n';
    }
}

static bool runError(const char* message)
{
    std::cerr << "Simulation stopped at t=" << currentTime << ": " << message
              << '\n';
    return false;
}

bool runSimulation(const char* path, Strategy strategy, Metrics& results)
{
    results = Metrics();
    if (!loadScenario(path))           // this also resets
        return false;

    std::cout << (strategy == FCFS ? "\n=== FCFS | earliest arrival first ===\n"
                                   : "\n=== PRIORITY | highest key first ===\n");

    while (true) {
        Event e;
        int external = peekEvent(e) ? e.time : NONE;
        int internal = nextTransitionTime();
        int next = external;
        if (next == NONE || (internal != NONE && internal < next))
            next = internal;
        if (next == NONE)
            break;                     // nothing left to do
        if (next < currentTime)
            return runError("a transition is scheduled in the past");
        currentTime = next;

        // first finish due trips
        if (!settle())
            return runError("transition processing failed");
        // then apply this minute's events in file order
        while (peekEvent(e) && e.time == currentTime) {
            dequeueEvent(e);
            if (!applyEvent(e)) {
                std::cerr << "Rejected event: type " << e.type << ", id "
                          << e.id << '\n';
                return runError("event could not be applied");
            }
        }
        if (!settle(external == currentTime))
            return runError("transition processing failed");
        // then dispatch
        if (!dispatchPending(strategy))
            return runError("dispatch failed");
    }

    Metrics totals;
    collectMetrics(totals);
    printReport(strategy, totals);
    results = totals;
    return true;
}
