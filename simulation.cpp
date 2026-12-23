// Member 4: event queue, loading, simulation and results
#include "common.h"

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

// global variables
static int currentTime = 0;
static Event events[MAX_EVENTS];      // event queue
static int head = 0;                  // front of queue
static int eventCount = 0;
static int lastQueuedTime = 0;        // events must be in time order

// Optional display names belong to the loaded scenario. Graph IDs stay numeric.
static std::string city;
static std::string places[MAX_LOCATIONS];
static std::string fullNames[MAX_LOCATIONS];

static long long decisionNanos = 0;
static int decisionCount = 0;
static int skippedEvents = 0;
static bool showTimeline = true;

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
    skippedEvents = 0;
    city.clear();
    for (int i = 0; i < MAX_LOCATIONS; ++i) {
        places[i].clear();
        fullNames[i].clear();
    }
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

std::string locationName(int location)
{
    if (isLocation(location, MAX_LOCATIONS) && !places[location].empty())
        return places[location];
    return "Location " + std::to_string(location);
}

std::string hospitalName(int id)
{
    std::string code = "H" + std::to_string(id);
    const Hospital* hospital = findHospital(id);
    if (!hospital || places[hospital->location].empty())
        return code;
    return places[hospital->location] + " (" + code + ")";
}

// Read a name up to the optional separator, trimming spaces at both ends.
static std::string readName(std::istringstream& in)
{
    std::string name;
    std::getline(in >> std::ws, name, '|');
    name.erase(name.find_last_not_of(" \t\r") + 1);
    // Keep labels on one line and prevent tabs or terminal controls in the table.
    for (char c : name)
        if (static_cast<unsigned char>(c) < 32 || c == 127)
            return "";
    return name;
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
        if (!(in >> word[0]) || word[0][0] == '#')
            continue;
        if (word[0] == "CITY" || word[0] == "LOCATION") {
            if (locations == 0 || eventsStarted)
                return loadError(line, "names must follow LOCATIONS and precede events");
            if (word[0] == "CITY") {
                std::string name = readName(in);
                if (!city.empty() || name.empty() || name.size() > 40 || !in.eof())
                    return loadError(line, "invalid or repeated CITY");
                city = name;
            } else {
                int id;
                if (!(in >> word[1]) || !toInt(word[1], id) || !isLocation(id, locations)
                    || !places[id].empty())
                    return loadError(line, "invalid or repeated LOCATION");
                places[id] = readName(in);
                if (places[id].empty() || places[id].size() > 32)
                    return loadError(line, "invalid location name");
                if (!in.eof()) {
                    fullNames[id] = readName(in);
                    if (fullNames[id].empty() || fullNames[id].size() > 52 || !in.eof())
                        return loadError(line, "invalid full location name");
                }
            }
            continue;
        }

        int words = 1;
        while (words < MAX_WORDS && in >> word[words])
            ++words;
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

// Keep the same columns for calls, road updates and ambulance movements.
static const int MINUTE_WIDTH = 8;
static const int EVENT_WIDTH = 12;
static const int CASE_WIDTH = 7;
static const int DETAIL_START = MINUTE_WIDTH + EVENT_WIDTH + CASE_WIDTH + 6;

static void printColumns(const std::string& minute, const std::string& action,
                         const std::string& caseName)
{
    std::cout << std::right << std::setw(MINUTE_WIDTH) << minute << "  "
              << std::left << std::setw(EVENT_WIDTH) << action << "  "
              << std::setw(CASE_WIDTH) << caseName << "  " << std::right;
}

// Continue long messages in the details column, including long routes.
static void printMessage(const std::string& text)
{
    const int width = REPORT_WIDTH - DETAIL_START;
    std::string::size_type start = 0;
    while (text.size() - start > width) {
        std::string::size_type split = text.rfind(' ', start + width);
        if (split == std::string::npos || split <= start)
            break;
        // Keep the arrow with the next stop when a route spans two lines.
        if (split > start + 3 && text.compare(split - 3, 3, " ->") == 0)
            split -= 3;
        std::cout << text.substr(start, split - start) << '\n'
                  << std::string(DETAIL_START, ' ');
        start = split + 1;
    }
    std::cout << text.substr(start) << '\n';
}

void printEvent(int minute, const char* action, int caseId, const std::string& details)
{
    if (!showTimeline)
        return;
    printColumns(std::to_string(minute), action,
                 caseId == NONE ? "" : "E" + std::to_string(caseId));
    printMessage(details);
}

void printDetail(const std::string& details)
{
    if (!showTimeline)
        return;
    std::cout << std::string(DETAIL_START, ' ');
    printMessage(details);
}

static std::string statusText(EmergencyStatus status)
{
    switch (status) {
    case PENDING:   return "pending";
    case ASSIGNED:  return "assigned";
    case ON_BOARD:  return "on board";
    case DELIVERED: return "delivered";
    default:        return "unknown";
    }
}

// applying events
static bool replan(const Event& e)
{
    std::string road = locationName(e.location) + " to " + locationName(e.otherLocation);
    if (e.type == COST)
        printEvent(e.time, "Travel time", NONE, road + " now takes " + std::to_string(e.value) + " min each way");
    else
        printEvent(e.time, e.type == BLOCK ? "Road closed" : "Road open", NONE,
                   road + (e.type == BLOCK ? " blocked in both directions" : " reopened in both directions"));
    Timer::time_point start = beginDecision();
    bool ok = replanAfterRoadChange(e.location, e.otherLocation, e.time);
    endDecision(start);
    return ok;
}

bool applyEvent(const Event& e)
{
    const std::string value = std::to_string(e.value);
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
        printEvent(e.time, "New call", e.id, locationName(e.location)
                   + "  |  Severity " + value + "/5  |  " + (e.required == ADVANCED ? "Advanced unit" : "Basic unit"));
        return true;
    }
    case SEVERITY: {
        // The same case can still be waiting in only one of the two runs.
        const Emergency* call = findEmergency(e.id);
        if (!call || e.value < 1 || e.value > 5)
            return false;
        if (call->status != PENDING) {
            ++skippedEvents;
            printEvent(e.time, "Skipped", e.id, "Severity " + value + " - already " + statusText(call->status));
            return true;
        }
        if (!updateSeverity(e.id, e.value))
            return false;
        printEvent(e.time, "Severity", e.id, "Changed to " + value);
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
        std::string target = hospitalName(e.id);
        if (e.value > hospital->occupied) {
            ++skippedEvents;
            printEvent(e.time, "Skipped", NONE, target + " cannot free " + value
                       + " (" + std::to_string(hospital->occupied) + " occupied)");
            return true;
        }
        if (!freeBeds(e.id, e.value))
            return false;
        printEvent(e.time, "Beds freed", NONE, target + " freed " + value
                   + (e.value == 1 ? " bed" : " beds"));
        return true;
    }
    case SET_CAPACITY: {
        const Hospital* hospital = findHospital(e.id);
        if (!hospital || e.value < 0)
            return false;
        std::string target = hospitalName(e.id);
        if (e.value < hospital->occupied + hospital->reserved) {
            ++skippedEvents;
            printEvent(e.time, "Skipped", NONE, target + " cannot reduce capacity to " + value);
            printDetail("  " + std::to_string(hospital->occupied) + " occupied + "
                        + std::to_string(hospital->reserved) + " reserved");
            return true;
        }
        if (!setHospitalCapacity(e.id, e.value))
            return false;
        printEvent(e.time, "Capacity", NONE, target + " now has " + value
                   + (e.value == 1 ? " bed" : " beds"));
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
    case NO_CAPABLE_UNIT:   return "No capable ambulance";
    case NO_FREE_UNIT:      return "No free ambulance";
    case NO_PATIENT_ROUTE:  return "No route to patient";
    case NO_FREE_BED:       return "No free hospital bed";
    case NO_HOSPITAL_ROUTE: return "No route to hospital";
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
            else if (lastReason[slot] != result) {
                const char* reason = reasonText(result);
                if (result == NO_FREE_UNIT && call->required == ADVANCED)
                    reason = "No advanced ambulance is free";
                printEvent(currentTime, "Waiting", call->id, reason);
            }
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
    m.endMinute = currentTime;
    m.skipped = skippedEvents;
}

// Both strategies start from the same resources, so list them only once.
static void printStartingResources()
{
    std::cout << "  Times, closures and bed counts are simulated.\n";
    if (ambulanceAt(0)) {
        std::cout << "\n  AMBULANCES AT START\n";
        for (int i = 0; i < MAX_AMBULANCES; ++i) {
            const Ambulance* a = ambulanceAt(i);
            if (!a)
                break;
            std::cout << "  " << std::left << std::setw(9) << "A" + std::to_string(a->id)
                      << std::setw(12) << (a->capability == ADVANCED ? "Advanced" : "Basic")
                      << std::right << "at " << locationName(a->location) << '\n';
        }
    }
    if (hospitalAt(0)) {
        std::cout << "\n  " << std::left << std::setw(62) << "HOSPITALS AT START"
                  << std::right << std::setw(14) << "FREE BEDS" << '\n';
        for (int i = 0; i < MAX_HOSPITALS; ++i) {
            const Hospital* h = hospitalAt(i);
            if (!h)
                break;
            std::string name = fullNames[h->location];
            if (name.empty())
                name = locationName(h->location);
            int free = h->capacity - h->occupied - h->reserved;
            std::string beds = std::to_string(free) + "/" + std::to_string(h->capacity);
            if (free == 0)
                beds += " FULL";
            std::cout << "  " << std::left << std::setw(9) << "H" + std::to_string(h->id)
                      << std::setw(53) << name << std::right << std::setw(14) << beds << '\n';
        }
    }
    std::cout << "\n  E = emergency call. Severity 5 is the most urgent.\n"
              << "  We choose the quickest route to a hospital with a free bed.\n";
}

static void printTimelineHeader(Strategy strategy)
{
    std::cout << '\n' << (strategy == PRIORITY
        ? "  1 / 2    PRIORITY    Highest priority score first"
        : "  2 / 2    FCFS        First come, first served") << '\n'
        << std::string(REPORT_WIDTH, '-') << '\n';
    printColumns("Minute", "Event", "Case");
    std::cout << "Details\n" << std::string(REPORT_WIDTH, '-') << '\n';
}

static void printUnfinished()
{
    std::cout << "\n  UNFINISHED CASES\n";
    for (int i = 0; i < MAX_EMERGENCIES; ++i) {
        const Emergency* call = emergencyAt(i);
        if (!call)
            break;
        if (call->status == DELIVERED)
            continue;
        printColumns("", call->status == PENDING ? "Waiting" : "On hold",
                     "E" + std::to_string(call->id));
        if (call->status == PENDING)
            printMessage(std::to_string(currentTime - call->arrivalTime)
                         + " min waiting - " + reasonText(lastReason[i]));
        else
            printMessage("Patient " + statusText(call->status) + " - no further trip scheduled");
    }
}

static std::string eventDescription(const Event& e)
{
    std::string id = std::to_string(e.id);
    switch (e.type) {
    case ARRIVE:       return "ARRIVE for E" + id;
    case SEVERITY:     return "SEVERITY for E" + id;
    case ONLINE:       return "ONLINE for A" + id;
    case OFFLINE:      return "OFFLINE for A" + id;
    case FREE_BEDS:    return "FREE_BEDS for " + hospitalName(e.id);
    case SET_CAPACITY: return "SET_CAPACITY for " + hospitalName(e.id);
    case BLOCK:
    case REOPEN:
    case COST: {
        std::string action = e.type == BLOCK ? "BLOCK" : (e.type == REOPEN ? "REOPEN" : "COST");
        return action + " on road " + locationName(e.location) + " to " + locationName(e.otherLocation);
    }
    default: return "unknown event";
    }
}

static bool runError(const std::string& message)
{
    std::cerr << "\nSimulation stopped at minute " << currentTime << " - " << message << '\n';
    return false;
}

bool runSimulation(const char* path, Strategy strategy, Metrics& results, bool detailed)
{
    results = Metrics();
    if (!loadScenario(path))           // this also resets
        return false;

    showTimeline = detailed;
    if (strategy == PRIORITY) {
        if (!city.empty())
            std::cout << "  " << city << "  |  Dispatch simulation\n";
        if (showTimeline)
            printStartingResources();
    }
    if (showTimeline)
        printTimelineHeader(strategy);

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
            if (!applyEvent(e))
                return runError("Rejected " + eventDescription(e));
        }
        if (!settle(external == currentTime))
            return runError("transition processing failed");
        // then dispatch
        if (!dispatchPending(strategy))
            return runError("dispatch failed");
    }

    collectMetrics(results);
    if (showTimeline) {
        if (results.arrivals == 0)
            std::cout << "  No emergency calls received.\n";
        if (results.delivered < results.arrivals)
            printUnfinished();
    }
    return true;
}
