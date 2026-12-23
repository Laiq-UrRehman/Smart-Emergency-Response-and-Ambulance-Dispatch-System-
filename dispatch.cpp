#include "common.h"
#include <climits>
#include <iomanip>
#include <sstream>

struct Trip {
    Assignment job;
    int patientTimes[MAX_LOCATIONS] = {};
    int hospitalTimes[MAX_LOCATIONS] = {};
};

struct Destination {
    int index = NONE;
    Route route;
};

static Ambulance ambulances[MAX_AMBULANCES];
static Hospital hospitals[MAX_HOSPITALS];
static Trip trips[MAX_AMBULANCES];
static int ambulanceCount;
static int hospitalCount;

void resetDispatch()
{
    for (int i = 0; i < ambulanceCount; ++i) {
        ambulances[i] = Ambulance();
        trips[i] = Trip();
    }
    for (int i = 0; i < hospitalCount; ++i)
        hospitals[i] = Hospital();
    ambulanceCount = 0;
    hospitalCount = 0;
}

static bool getRoute(int from, int to, Route& route)
{
    if (from < 0 || from >= MAX_LOCATIONS || to < 0 || to >= MAX_LOCATIONS)
        return false;
    if (!shortestPath(from, to, route) || route.minutes < 0 ||
        route.length < 1 || route.length > MAX_LOCATIONS)
        return false;
    return route.locations[0] == from && route.locations[route.length - 1] == to;
}

static bool validLocation(int location)
{
    Route route;
    return getRoute(location, location, route) && route.length == 1 && route.minutes == 0;
}

static int hospitalIndex(int id)
{
    for (int i = 0; i < hospitalCount; ++i)
        if (hospitals[i].id == id)
            return i;
    return NONE;
}

bool addAmbulance(const Ambulance& ambulance)
{
    if (ambulanceCount == MAX_AMBULANCES || ambulance.id <= 0 ||
        (ambulance.capability != BASIC && ambulance.capability != ADVANCED) ||
        !validLocation(ambulance.location) || findAmbulanceIndex(ambulance.id) != NONE)
        return false;

    if (!registerAmbulanceId(ambulance.id, ambulanceCount))
        return false;
    ambulances[ambulanceCount++] = ambulance;
    return true;
}

bool addHospital(const Hospital& hospital)
{
    if (hospitalCount == MAX_HOSPITALS || hospital.id <= 0 ||
        hospitalIndex(hospital.id) != NONE || !validLocation(hospital.location) ||
        hospital.occupied < 0 || hospital.occupied > hospital.capacity || hospital.reserved != 0)
        return false;

    hospitals[hospitalCount++] = hospital;
    return true;
}

const Ambulance* ambulanceAt(int index)
{
    if (index < 0 || index >= ambulanceCount)
        return nullptr;
    return &ambulances[index];
}

const Hospital* hospitalAt(int index)
{
    if (index < 0 || index >= hospitalCount)
        return nullptr;
    return &hospitals[index];
}

const Hospital* findHospital(int id)
{
    return hospitalAt(hospitalIndex(id));
}

bool freeBeds(int hospitalId, int count)
{
    int h = hospitalIndex(hospitalId);
    if (h == NONE || count <= 0 || count > hospitals[h].occupied)
        return false;
    hospitals[h].occupied -= count;
    return true;
}

bool setHospitalCapacity(int hospitalId, int capacity)
{
    int h = hospitalIndex(hospitalId);
    if (h == NONE || capacity < hospitals[h].occupied + hospitals[h].reserved)
        return false;
    hospitals[h].capacity = capacity;
    return true;
}

static void considerHospital(int from, int h, Destination& best)
{
    Route route;
    if (!getRoute(from, hospitals[h].location, route))
        return;

    if (best.index == NONE || route.minutes < best.route.minutes ||
        (route.minutes == best.route.minutes && hospitals[h].id < hospitals[best.index].id)) {
        best.index = h;
        best.route = route;
    }
}

static Destination chooseHospital(int from, int reservedId, bool& hasBed)
{
    Destination best;
    hasBed = false;
    for (int h = 0; h < hospitalCount; ++h) {
        const Hospital& hospital = hospitals[h];
        if (hospital.id == reservedId || hospital.occupied + hospital.reserved < hospital.capacity) {
            hasBed = true;
            considerHospital(from, h, best);
        }
    }
    return best;
}

static bool arrivalTimes(const Route& route, int start, int times[])
{
    if (start < 0 || route.minutes > INT_MAX - start)
        return false;

    times[0] = start;
    for (int i = 1; i < route.length; ++i) {
        int cost = route.minutes;
        if (route.length > 2) {
            Route edge;
            if (!getRoute(route.locations[i - 1], route.locations[i], edge))
                return false;
            cost = edge.minutes;
        }
        if (cost > INT_MAX - times[i - 1])
            return false;
        times[i] = times[i - 1] + cost;
    }
    return times[route.length - 1] == start + route.minutes;
}

static void startLeg(Trip& trip, bool onBoard)
{
    Assignment& job = trip.job;
    const Route& route = onBoard ? job.toHospital : job.toPatient;
    job.nextStop = route.length == 1 ? 0 : 1;
    job.nextTime = onBoard ? trip.hospitalTimes[job.nextStop] : trip.patientTimes[job.nextStop];
}

static void replaceTrip(int unit, const Trip& planned)
{
    int oldId = trips[unit].job.hospitalId;
    int newId = planned.job.hospitalId;
    if (oldId != newId) {
        if (newId != NONE)
            ++hospitals[hospitalIndex(newId)].reserved;
        if (oldId != NONE)
            --hospitals[hospitalIndex(oldId)].reserved;
    }
    trips[unit] = planned;
}

static bool canDivert(int emergencyId)
{
    const Emergency* old = findEmergency(emergencyId);
    return old && old->status == ASSIGNED && old->severity < 5;
}

static void printRoute(const char* leg, const Route& route)
{
    std::ostringstream line;
    line << std::left << std::setw(11) << leg << std::right
         << ' ' << std::setw(3) << route.minutes << " min  ";
    for (int i = 0; i < route.length; ++i) {
        if (i > 0)
            line << " -> ";
        line << locationName(route.locations[i]);
    }
    printDetail(line.str());
}

static void printAssignment(int unit, const Emergency& e, int now, int displaced)
{
    const Ambulance& a = ambulances[unit];
    const Assignment& job = trips[unit].job;
    int travel = job.toPatient.minutes + job.toHospital.minutes;
    std::string unitName = "A" + std::to_string(a.id)
                         + (a.capability == ADVANCED ? " (advanced)" : " (basic)");
    printEvent(now, "Dispatched", e.id, unitName + " to " + hospitalName(job.hospitalId)
               + " | " + std::to_string(travel) + " min total");
    printRoute("To patient", job.toPatient);
    printRoute("To hospital", job.toHospital);
    if (a.capability == ADVANCED && e.required == BASIC)
        printDetail("  Score " + std::to_string(job.toPatient.minutes)
                    + " + 5 = " + std::to_string(job.toPatient.minutes + 5) + " (selection only)");
    if (displaced != NONE)
        printEvent(now, "Requeued", displaced, "Unit diverted before pickup for E" + std::to_string(e.id));
}

static bool assignTrip(int unit, const Trip& planned, int now)
{
    int oldId = trips[unit].job.emergencyId;
    if (oldId != NONE && !setEmergencyStatus(oldId, PENDING, now))
        return false;

    if (!setEmergencyStatus(planned.job.emergencyId, ASSIGNED, now)) {
        if (oldId != NONE && !setEmergencyStatus(oldId, ASSIGNED, now))
            replaceTrip(unit, Trip());
        return false;
    }
    replaceTrip(unit, planned);
    return true;
}

DispatchResult tryDispatch(int emergencyId, int now)
{
    if (emergencyId <= 0 || now < 0)
        return NOT_PENDING;
    const Emergency* e = findEmergency(emergencyId);
    if (!e || e->status != PENDING || e->arrivalTime < 0 || e->arrivalTime > now ||
        e->severity < 1 || e->severity > 5 || (e->required != BASIC && e->required != ADVANCED))
        return NOT_PENDING;

    bool hasBed;
    Destination open = chooseHospital(e->location, NONE, hasBed);
    DispatchResult reason = NO_CAPABLE_UNIT;
    int passes = e->severity == 5 ? 2 : 1;

    for (int pass = 0; pass < passes; ++pass) {
        int best = NONE;
        long long bestScore = 0;
        Trip planned;
        for (int i = 0; i < ambulanceCount; ++i) {
            const Ambulance& unit = ambulances[i];
            const Assignment& old = trips[i].job;
            if (e->required == ADVANCED && unit.capability != ADVANCED)
                continue;
            if (reason == NO_CAPABLE_UNIT)
                reason = NO_FREE_UNIT;
            if (!unit.inService)
                continue;
            if (pass == 0 && old.emergencyId != NONE)
                continue;
            if (pass == 1 && (old.emergencyId == NONE || !canDivert(old.emergencyId)))
                continue;

            Route pickup;
            if (!getRoute(unit.location, e->location, pickup)) {
                if (reason == NO_FREE_UNIT)
                    reason = NO_PATIENT_ROUTE;
                continue;
            }

            Destination destination = open;
            if (pass == 1)
                considerHospital(e->location, hospitalIndex(old.hospitalId), destination);
            if (destination.index == NONE) {
                reason = hasBed || pass == 1 ? NO_HOSPITAL_ROUTE : NO_FREE_BED;
                continue;
            }

            long long score = pickup.minutes;
            if (unit.capability == ADVANCED && e->required == BASIC)
                score += 5;
            if (best == NONE || score < bestScore ||
                (score == bestScore && unit.id < ambulances[best].id)) {
                best = i;
                bestScore = score;
                planned.job.emergencyId = emergencyId;
                planned.job.hospitalId = hospitals[destination.index].id;
                planned.job.toPatient = pickup;
                planned.job.toHospital = destination.route;
            }
        }
        if (best == NONE)
            continue;

        const Route& pickup = planned.job.toPatient;
        if (!arrivalTimes(pickup, now, planned.patientTimes))
            return NO_PATIENT_ROUTE;
        if (!arrivalTimes(planned.job.toHospital, now + pickup.minutes, planned.hospitalTimes))
            return NO_HOSPITAL_ROUTE;
        startLeg(planned, false);
        int displaced = trips[best].job.emergencyId;
        if (!assignTrip(best, planned, now))
            return NOT_PENDING;
        printAssignment(best, *e, now, displaced);
        return DISPATCHED;
    }
    return reason;
}

static int nextUnit()
{
    int best = NONE;
    for (int i = 0; i < ambulanceCount; ++i) {
        int time = trips[i].job.nextTime;
        if (time == NONE || !ambulances[i].inService)
            continue;
        if (best == NONE || time < trips[best].job.nextTime ||
            (time == trips[best].job.nextTime && ambulances[i].id < ambulances[best].id))
            best = i;
    }
    return best;
}

int nextTransitionTime()
{
    int unit = nextUnit();
    return unit == NONE ? NONE : trips[unit].job.nextTime;
}

static bool advanceUnit(int unit)
{
    Trip& trip = trips[unit];
    Assignment& job = trip.job;
    const Emergency* e = findEmergency(job.emergencyId);
    if (!e || (e->status != ASSIGNED && e->status != ON_BOARD))
        return false;

    bool onBoard = e->status == ON_BOARD;
    const Route& leg = onBoard ? job.toHospital : job.toPatient;
    int stop = job.nextStop;
    if (stop < 0 || stop >= leg.length)
        return false;
    if (stop + 1 < leg.length) {
        ambulances[unit].location = leg.locations[stop];
        ++job.nextStop;
        job.nextTime = onBoard ? trip.hospitalTimes[stop + 1] : trip.patientTimes[stop + 1];
        return true;
    }

    EmergencyStatus status = onBoard ? DELIVERED : ON_BOARD;
    if (!setEmergencyStatus(job.emergencyId, status, job.nextTime))
        return false;

    ambulances[unit].location = leg.locations[stop];
    std::string unitName = "A" + std::to_string(ambulances[unit].id);
    if (onBoard) {
        int h = hospitalIndex(job.hospitalId);
        --hospitals[h].reserved;
        ++hospitals[h].occupied;
        int free = hospitals[h].capacity - hospitals[h].occupied - hospitals[h].reserved;
        printEvent(job.nextTime, "Delivered", job.emergencyId, unitName + " at "
                   + hospitalName(job.hospitalId) + "  |  " + std::to_string(free)
                   + (free == 1 ? " free bed" : " free beds"));
        if (free == 0 && hospitals[h].reserved > 0)
            printDetail("  " + std::to_string(hospitals[h].occupied)
                        + " occupied + " + std::to_string(hospitals[h].reserved) + " reserved");
        trip = Trip();
    } else {
        printEvent(job.nextTime, "Picked up", job.emergencyId, unitName + " at "
                   + locationName(ambulances[unit].location) + ", heading to " + hospitalName(job.hospitalId));
        startLeg(trip, true);
    }
    return true;
}

static bool requeue(int unit, int now)
{
    int id = trips[unit].job.emergencyId;
    if (!setEmergencyStatus(id, PENDING, now))
        return false;
    replaceTrip(unit, Trip());
    return true;
}

static void pauseTrip(int unit)
{
    Assignment& job = trips[unit].job;
    job.nextStop = NONE;
    job.nextTime = NONE;
    job.toHospital = Route();
}

static bool replanTrip(int unit, int now, bool changePickup)
{
    Trip planned = trips[unit];
    Assignment& job = planned.job;
    const Emergency* e = findEmergency(job.emergencyId);
    if (!e || (e->status != ASSIGNED && e->status != ON_BOARD))
        return false;

    bool onBoard = e->status == ON_BOARD;
    int location = ambulances[unit].location;
    if (!onBoard && (changePickup || job.nextTime == NONE)) {
        if (!getRoute(location, e->location, job.toPatient) ||
            !arrivalTimes(job.toPatient, now, planned.patientTimes))
            return false;
        startLeg(planned, false);
    }

    int from = onBoard ? location : e->location;
    int start = onBoard ? now : planned.patientTimes[job.toPatient.length - 1];
    bool hasBed;
    Destination best = chooseHospital(from, job.hospitalId, hasBed);
    if (best.index == NONE || !arrivalTimes(best.route, start, planned.hospitalTimes))
        return false;

    job.toHospital = best.route;
    job.hospitalId = hospitals[best.index].id;
    if (onBoard)
        startLeg(planned, true);
    replaceTrip(unit, planned);
    printEvent(now, "Rerouted", job.emergencyId, "A" + std::to_string(ambulances[unit].id)
               + " to " + hospitalName(job.hospitalId));
    if (!onBoard && changePickup)
        printRoute("To patient", job.toPatient);
    printRoute("To hospital", job.toHospital);
    return true;
}

bool setAmbulanceInService(int id, bool inService, int now)
{
    int i = findAmbulanceIndex(id);
    if (now < 0 || i < 0 || i >= ambulanceCount || ambulances[i].id != id)
        return false;
    if (ambulances[i].inService == inService)
        return true;

    std::string unitName = "A" + std::to_string(id);
    printEvent(now, inService ? "Online" : "Offline", NONE, unitName);
    int caseId = trips[i].job.emergencyId;
    if (caseId != NONE) {
        const Emergency* e = findEmergency(caseId);
        if (!e)
            return false;
        if (!inService && e->status == ASSIGNED) {
            if (!requeue(i, now))
                return false;
            printEvent(now, "Requeued", caseId, unitName + " went offline before pickup");
        } else if (!inService) {
            pauseTrip(i);
            printEvent(now, "On hold", caseId, "Patient remains on board " + unitName);
        } else if (!replanTrip(i, now, false)) {
            printEvent(now, "On hold", caseId, "Still waiting for a hospital route");
        }
    }
    ambulances[i].inService = inService;
    return true;
}

static bool usesRoad(const Route& route, int next, int from, int to)
{
    if (next < 1)
        return false;
    for (int j = next; j < route.length; ++j) {
        int a = route.locations[j - 1];
        int b = route.locations[j];
        if ((a == from && b == to) || (a == to && b == from))
            return true;
    }
    return false;
}

bool replanAfterRoadChange(int from, int to, int now)
{
    if (now < 0 || from == to || !validLocation(from) || !validLocation(to))
        return false;
    bool allHandled = true;
    for (int i = 0; i < ambulanceCount; ++i) {
        const Assignment& job = trips[i].job;
        if (job.emergencyId == NONE || !ambulances[i].inService)
            continue;

        const Emergency* e = findEmergency(job.emergencyId);
        if (!e) {
            pauseTrip(i);
            allHandled = false;
            printEvent(now, "Paused", job.emergencyId, "A" + std::to_string(ambulances[i].id)
                       + " cannot find the emergency record");
            continue;
        }
        bool onBoard = e->status == ON_BOARD;
        bool pickupChanged = !onBoard && usesRoad(job.toPatient, job.nextStop, from, to);
        int next = onBoard ? job.nextStop : 1;
        if (!pickupChanged && job.nextTime != NONE && !usesRoad(job.toHospital, next, from, to))
            continue;
        if (replanTrip(i, now, pickupChanged))
            continue;

        int id = job.emergencyId;
        if (onBoard) {
            if (job.nextTime == NONE)
                continue;
            pauseTrip(i);
            printEvent(now, "On hold", id, "On board - no reachable hospital with a bed");
        } else if (requeue(i, now)) {
            printEvent(now, "Requeued", id, "Road change prevents a complete trip");
        } else {
            pauseTrip(i);
            allHandled = false;
            printEvent(now, "Paused", id, "Could not return case to pending");
        }
    }
    return allHandled;
}

bool processDueTransitions(int now)
{
    if (now < 0)
        return false;

    bool resumed;
    do {
        resumed = false;
        for (int i = 0; i < ambulanceCount; ++i) {
            const Assignment& job = trips[i].job;
            if (!ambulances[i].inService || job.emergencyId == NONE || job.nextTime != NONE)
                continue;
            if (replanTrip(i, now, false))
                resumed = true;
        }
    } while (resumed);

    int unit = nextUnit();
    while (unit != NONE && trips[unit].job.nextTime <= now) {
        if (!advanceUnit(unit))
            return false;
        unit = nextUnit();
    }
    return true;
}
