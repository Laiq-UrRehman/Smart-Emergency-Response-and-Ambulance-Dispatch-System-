#include "common.h"

static int currentTime = 0;
static Event events[MAX_EVENTS];

void resetSimulation()
{
    currentTime = 0;
    for (int i = 0; i < MAX_EVENTS; ++i)
        events[i] = Event();
    // TODO: reset the FIFO positions when the queue is implemented.
    resetGraph();
    resetEmergencies();
    resetDispatch();
}

bool loadScenario(const char* /*path*/)
{
    // TODO: validate each line, load initial records and enqueue ordered events.
    return false;
}

bool enqueueEvent(const Event& /*event*/)
{
    // TODO: append to the manual FIFO only if space and time order allow.
    return false;
}

bool peekEvent(Event& event)
{
    // TODO: read the next input event without removing it.
    event = Event();
    return false;
}

bool dequeueEvent(Event& event)
{
    // TODO: remove and return the oldest input event if present.
    event = Event();
    return false;
}

bool applyEvent(const Event& /*event*/)
{
    // TODO: call the owning module and notify dispatch of road changes.
    return false;
}

bool runSimulation(const char* /*path*/, Strategy /*strategy*/, Metrics& results)
{
    // TODO: reset and reload per run. Merge the FIFO clock with nextTransitionTime().
    // TODO: dispatch in the requested order and measure actual outcomes.
    results = Metrics();
    return false;
}
