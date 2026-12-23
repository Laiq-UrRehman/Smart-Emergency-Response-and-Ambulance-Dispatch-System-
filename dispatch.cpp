#include "common.h"

static Ambulance ambulances[MAX_AMBULANCES];
static Assignment assignments[MAX_AMBULANCES];
static Hospital hospitals[MAX_HOSPITALS];

void resetDispatch()
{
    for (int i = 0; i < MAX_AMBULANCES; ++i) {
        ambulances[i] = Ambulance();
        assignments[i] = Assignment();
    }
    for (int i = 0; i < MAX_HOSPITALS; ++i)
        hospitals[i] = Hospital();
}

bool addAmbulance(const Ambulance& /*ambulance*/)
{
    // TODO: validate a free slot and register its index with Member 2.
    return false;
}

bool addHospital(const Hospital& /*hospital*/)
{
    // TODO: check ID, location, storage space and initial bed counts.
    return false;
}

const Ambulance* ambulanceAt(int /*index*/)
{
    // TODO: check the index and return the current record or nullptr.
    return nullptr;
}

DispatchResult tryDispatch(int /*emergencyId*/, int /*now*/)
{
    // TODO: check capability, both routes and a bed before committing anything.
    // Return a reason on failure. Only consider a legal pre-pickup diversion.
    return NOT_IMPLEMENTED;
}

bool setAmbulanceInService(int /*id*/, bool /*inService*/, int /*now*/)
{
    // TODO: handle pre-pickup release and safe pauses with a patient on board.
    return false;
}

bool freeBeds(int /*hospitalId*/, int /*count*/)
{
    // TODO: release occupied beds only, preserving all reservations.
    return false;
}

bool setHospitalCapacity(int /*hospitalId*/, int /*capacity*/)
{
    // TODO: reject a total below occupied plus reserved.
    return false;
}

bool replanAfterRoadChange(int /*from*/, int /*to*/, int /*now*/)
{
    // TODO: reconsider affected journeys from their last reached locations.
    return false;
}

int nextTransitionTime()
{
    // TODO: find the earliest scheduled stop across active assignments.
    return NONE;
}

bool processDueTransitions(int /*now*/)
{
    // TODO: advance due stops, record pickups, then convert beds on delivery.
    return false;
}
