#include "common.h"

static Emergency emergencies[MAX_EMERGENCIES];

void resetEmergencies()
{
    for (int i = 0; i < MAX_EMERGENCIES; ++i)
        emergencies[i] = Emergency();
    // TODO: clear the pending heap and free both sets of hash chains.
}

bool addEmergency(const Emergency& /*emergency*/)
{
    // TODO: validate a new arrival, store it once and index its slot.
    return false;
}

bool updateSeverity(int /*id*/, int /*severity*/)
{
    // TODO: find a pending case, update its key and restore heap order.
    return false;
}

bool setEmergencyStatus(int /*id*/, EmergencyStatus /*status*/, int /*now*/)
{
    // TODO: update timestamps and pending membership together.
    return false;
}

const Emergency* findEmergency(int /*id*/)
{
    // TODO: follow the emergency ID chain to its record.
    return nullptr;
}

const Emergency* emergencyAt(int /*index*/)
{
    // TODO: return a read-only record only for a populated slot.
    return nullptr;
}

long long priorityKey(const Emergency& /*emergency*/)
{
    // TODO: validate severity and arrival time before computing a signed key.
    return NO_KEY;
}

int pendingInOrder(Strategy /*strategy*/, int /*ids*/[], int /*capacity*/)
{
    // TODO: check space first. List each pending ID once without consuming it.
    return NONE;
}

bool registerAmbulanceId(int /*id*/, int /*index*/)
{
    // TODO: store only the ID and valid dispatch array index in this chain.
    return false;
}

int findAmbulanceIndex(int /*id*/)
{
    // TODO: search the ambulance ID chain.
    return NONE;
}
