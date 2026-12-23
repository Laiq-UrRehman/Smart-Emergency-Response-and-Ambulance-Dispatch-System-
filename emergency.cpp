#include "common.h"
#include <new>

// Packed records never move. Both the heap and the ID index store array slots.
static Emergency emergencies[MAX_EMERGENCIES];
static int emergencyCount = 0;
// A requeued case keeps its first assignment time, so track its latest change too.
static int lastChange[MAX_EMERGENCIES];

struct IdNode {
    int id;
    int index;
    IdNode* next;
};

struct IdIndex {
    // A prime just above the maximum number of records keeps the load below 1.
    static const int BUCKETS = 1009;
    IdNode* heads[BUCKETS] = {};

    int find(int id) const
    {
        if (id <= 0)
            return NONE;

        for (IdNode* node = heads[id % BUCKETS]; node != nullptr; node = node->next)
            if (node->id == id)
                return node->index;
        return NONE;
    }

    bool insert(int id, int index)
    {
        if (id <= 0 || find(id) != NONE)
            return false;

        int bucket = id % BUCKETS;
        IdNode* node = new (std::nothrow) IdNode{id, index, heads[bucket]};
        if (node == nullptr)
            return false;
        heads[bucket] = node;
        return true;
    }

    void clear()
    {
        for (int i = 0; i < BUCKETS; ++i) {
            while (heads[i] != nullptr) {
                IdNode* old = heads[i];
                heads[i] = old->next;
                delete old;
            }
        }
    }

    ~IdIndex()
    {
        clear();
    }
};

static IdIndex emergencyIds;
static IdIndex ambulanceIds;
static bool ambulanceSlotUsed[MAX_AMBULANCES] = {};

bool registerAmbulanceId(int id, int index)
{
    if (index < 0 || index >= MAX_AMBULANCES || ambulanceSlotUsed[index])
        return false;
    if (!ambulanceIds.insert(id, index))
        return false;

    ambulanceSlotUsed[index] = true;
    return true;
}

int findAmbulanceIndex(int id)
{
    return ambulanceIds.find(id);
}

const Emergency* emergencyAt(int index)
{
    if (index < 0 || index >= emergencyCount)
        return nullptr;
    return &emergencies[index];
}

const Emergency* findEmergency(int id)
{
    return emergencyAt(emergencyIds.find(id));
}

long long priorityKey(const Emergency& emergency)
{
    if (emergency.severity < 1 || emergency.severity > 5 ||
        emergency.arrivalTime < 0 || emergency.arrivalTime > MAX_EVENT_TIME)
        return NO_KEY;

    // With arrival in [0, 100000], severity 1-4 scores -99990..40.
    // Severity 5 scores 50..100050. Compute in signed 64-bit arithmetic.
    long long key = 10LL * emergency.severity - emergency.arrivalTime;
    if (emergency.severity == 5)
        key += 100000LL;
    return key;
}

static bool higherPriority(int a, int b)
{
    long long first = priorityKey(emergencies[a]);
    long long second = priorityKey(emergencies[b]);
    if (first != second)
        return first > second;
    return emergencies[a].id < emergencies[b].id;
}

struct PendingHeap {
    int slots[MAX_EMERGENCIES];
    int size = 0;

    int peek() const
    {
        return size == 0 ? NONE : slots[0];
    }

    int positionOf(int slot) const
    {
        for (int i = 0; i < size; ++i)
            if (slots[i] == slot)
                return i;
        return NONE;
    }

    void swapSlots(int a, int b)
    {
        int temp = slots[a];
        slots[a] = slots[b];
        slots[b] = temp;
    }

    void siftUp(int i)
    {
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (!higherPriority(slots[i], slots[parent]))
                break;
            swapSlots(i, parent);
            i = parent;
        }
    }

    void siftDown(int i)
    {
        while (2 * i + 1 < size) {
            int child = 2 * i + 1;
            int right = child + 1;
            if (right < size && higherPriority(slots[right], slots[child]))
                child = right;
            if (!higherPriority(slots[child], slots[i]))
                break;
            swapSlots(i, child);
            i = child;
        }
    }

    void repair(int i)
    {
        if (i > 0 && higherPriority(slots[i], slots[(i - 1) / 2]))
            siftUp(i);
        else
            siftDown(i);
    }

    // The caller checks capacity before committing a new record or requeue.
    void insert(int slot)
    {
        slots[size] = slot;
        ++size;
        siftUp(size - 1);
    }

    // A feasible case can be below a skipped case, so remove any known position.
    bool removeAt(int i)
    {
        if (i < 0 || i >= size)
            return false;
        --size;
        if (i < size) {
            slots[i] = slots[size];
            repair(i);
        }
        return true;
    }
};

static PendingHeap pending;

void resetEmergencies()
{
    pending.size = 0;
    emergencyIds.clear();
    ambulanceIds.clear();
    for (int i = 0; i < MAX_AMBULANCES; ++i)
        ambulanceSlotUsed[i] = false;
    // Old slots are inaccessible and are fully overwritten on the next arrival.
    emergencyCount = 0;
}

bool addEmergency(const Emergency& emergency)
{
    if (emergencyCount >= MAX_EMERGENCIES || pending.size >= MAX_EMERGENCIES ||
        emergency.location < 0 || emergency.location >= MAX_LOCATIONS ||
        (emergency.required != BASIC && emergency.required != ADVANCED) ||
        priorityKey(emergency) == NO_KEY)
        return false;

    // Accept a fresh default record or the PENDING record from applyEvent.
    if ((emergency.status != UNSET && emergency.status != PENDING) ||
        emergency.firstAssignedAt != NONE || emergency.pickedUpAt != NONE ||
        emergency.deliveredAt != NONE)
        return false;

    int slot = emergencyCount;
    if (!emergencyIds.insert(emergency.id, slot))
        return false;

    emergencies[slot] = emergency;
    emergencies[slot].status = PENDING;
    lastChange[slot] = emergency.arrivalTime;
    ++emergencyCount;
    pending.insert(slot);
    return true;
}

bool updateSeverity(int id, int severity)
{
    int slot = emergencyIds.find(id);
    if (slot == NONE || emergencies[slot].status != PENDING || severity < 1 || severity > 5)
        return false;

    // The hash gives a record slot. Its heap position changes after swaps.
    int position = pending.positionOf(slot);
    if (position == NONE)
        return false;
    emergencies[slot].severity = severity;
    pending.repair(position);
    return true;
}

bool setEmergencyStatus(int id, EmergencyStatus status, int now)
{
    int slot = emergencyIds.find(id);
    if (slot == NONE || now < lastChange[slot])
        return false;

    Emergency& call = emergencies[slot];
    if (call.status == PENDING && status == ASSIGNED) {
        int position = pending.positionOf(slot);
        if (!pending.removeAt(position))
            return false;
        if (call.firstAssignedAt == NONE)
            call.firstAssignedAt = now;
    } else if (call.status == ASSIGNED && status == PENDING) {
        // Diversion or cancellation before pickup. Keep the original wait history.
        if (pending.size >= MAX_EMERGENCIES)
            return false;
        pending.insert(slot);
    } else if (call.status == ASSIGNED && status == ON_BOARD) {
        call.pickedUpAt = now;
    } else if (call.status == ON_BOARD && status == DELIVERED) {
        call.deliveredAt = now;
    } else {
        return false;
    }

    call.status = status;
    lastChange[slot] = now;
    return true;
}

static bool arrivedEarlier(int a, int b)
{
    if (emergencies[a].arrivalTime != emergencies[b].arrivalTime)
        return emergencies[a].arrivalTime < emergencies[b].arrivalTime;
    return emergencies[a].id < emergencies[b].id;
}

int pendingInOrder(Strategy strategy, int ids[], int capacity)
{
    if ((strategy != PRIORITY && strategy != FCFS) || capacity < pending.size ||
        (pending.size > 0 && ids == nullptr))
        return NONE;

    // Work on a copy. Only a successful assignment removes a live request.
    PendingHeap copy;
    copy.size = pending.size;
    for (int i = 0; i < copy.size; ++i)
        copy.slots[i] = pending.slots[i];

    if (strategy == PRIORITY) {
        for (int i = 0; i < pending.size; ++i) {
            int slot = copy.peek();
            if (slot == NONE)
                return NONE;
            ids[i] = emergencies[slot].id;
            copy.removeAt(0);
        }
    } else {
        // FCFS uses insertion sort on the same pending slots, ignoring severity.
        for (int i = 1; i < copy.size; ++i) {
            int slot = copy.slots[i];
            int j = i;
            while (j > 0 && arrivedEarlier(slot, copy.slots[j - 1])) {
                copy.slots[j] = copy.slots[j - 1];
                --j;
            }
            copy.slots[j] = slot;
        }
        for (int i = 0; i < copy.size; ++i)
            ids[i] = emergencies[copy.slots[i]].id;
    }
    return pending.size;
}
