# Smart Emergency Response and Ambulance Dispatch System

CSC211 Data Structures Lab · COMSATS University Islamabad · Fall 2026

This C++11 starter is for a classroom simulation with synthetic data. The eventual
program will choose an emergency, ambulance, route and hospital as conditions
change. **Only initialization and the two startup messages work today.** The
program does not read the scenario yet. Never use it for real emergency response.

## Build and run

From the project directory, use GCC on Linux or MinGW-w64 g++ on Windows.

```sh
g++ -std=c++11 main.cpp graph.cpp emergency.cpp dispatch.cpp simulation.cpp -o ambulance
```

Run `./ambulance` on Linux or `.\ambulance.exe` in Windows PowerShell.
The complete starter output is

```text
Ambulance Dispatch System - Project Initialized
Core modules are under development.
```

## Files and team

```text
ambulance-dispatch/
├── main.cpp
├── common.h
├── graph.cpp
├── emergency.cpp
├── dispatch.cpp
├── simulation.cpp
├── scenario.txt
├── README.md
└── .gitignore
```

The proposal lists three members. **A fourth requires a convincing justification
and prior instructor approval.** The following split is a plan for an approved
group of four. The percentages estimate effort.

| Member | Branch | File and responsibility | Estimate |
|---|---|---|---:|
| 1 | `graph-routing` | `graph.cpp` — roads and shortest paths | 27% |
| 2 | `emergency-management` | `emergency.cpp` — records, ordering and both ID indexes | 27% |
| 3 | `ambulance-dispatch` | `dispatch.cpp` — units, hospitals and assignments | 27% |
| 4 | `event-simulation` | `simulation.cpp` — input, clock, events and measurement | 19% |

Everyone reviews changes to `common.h`, integrates in `main.cpp`, tests and
writes up their own work. Keep individual commits and dated test evidence.
Record actual contributions in the report matrix, totaling 100%. Each member
must explain the full solution, justify complexity and make live changes.

## Shared contracts

Function declarations live in `common.h`. Today, `tryDispatch` returns
`NOT_IMPLEMENTED`, `pendingInOrder` returns `NONE` and `runSimulation` returns
`false`. Remove the comment markers around unused parameter names as you
implement each stub. Build the core structures by hand.

The following contracts describe **future behavior**.

- IDs are positive integers unique within their type. E1, A1 and H1 all use
  ID `1` in different stores. Array indices and locations start at 0. Never
  use an ID directly as an array index.
- Limits per run are 64 locations, 512 undirected roads, 1,000 emergencies,
  64 ambulances, 32 hospitals and 5,000 external events. Check bounds before
  every write. Reject overflow, duplicate IDs and invalid references.
- Times are integer minutes. External times range from 0 to 100,000 inclusive.
  Internal trips may finish later. Use 64-bit intermediates for sums and keys,
  and check the range before storing an `int`.
- A failed operation returns `false`, a missing record `nullptr`, a missing
  index, time or count `NONE` (-1), and an invalid key `NO_KEY`. A failed route
  has length 0 and minutes `NONE`. A successful route lists both endpoints
  in at most 64 slots. A trip to the same location uses one slot and 0 minutes.
- `resetSimulation()` clears time and input and calls `resetGraph()`,
  `resetEmergencies()` and `resetDispatch()`. Each future `runSimulation` must
  reset, reload the same source with `loadScenario`, and start fresh metrics.
  Use results only on success. Do not retain pointers across resets.

## Implementation checklist

### 1. Graph and routing

- [ ] Confirm Dijkstra with the instructor. Lab 11 names it, but we found no
      worked implementation. Use a manual min-heap and reconstruct the route.
- [ ] Implement `setLocationCount` and `addRoad`. Build linked adjacency lists
      whose two directions reference one road. Update it with `setRoadBlocked`
      and `setRoadCost`. Clean up nodes on reset.
- [ ] Implement `shortestPath`. Ignore blocked roads. Break equal heap distances
      by lower location index and keep the first predecessor on equal cost.

### 2. Emergency management

- [ ] Implement `addEmergency`, `findEmergency` and `emergencyAt` over a packed
      record array. Build separate chained hash indexes for cases and units.
      `registerAmbulanceId` stores the dispatch slot. Use `findAmbulanceIndex`
      then `ambulanceAt` to read the one current ambulance record.
- [ ] Implement `priorityKey` and a manual max-heap of pending record indices.
      The key is `10LL * severity - arrivalTime`, plus `100000LL` for severity 5.
      The latest critical arrival scores 50, above the largest noncritical
      score of 40. A valid score can be negative. `updateSeverity` repairs the heap.
- [ ] Implement `pendingInOrder` as a non-destructive snapshot into the caller's
      ID array. Return 0 for empty or `NONE` if it cannot fit. PRIORITY uses
      highest key first. First come, first served (FCFS) uses earliest arrival
      first. Both break ties by
      lower emergency ID. `setEmergencyStatus` tracks PENDING → ASSIGNED →
      ON_BOARD → DELIVERED and stamps times. Requeue a displaced case with its
      original arrival and first assignment time.

### 3. Ambulance and hospital dispatch

- [ ] Implement `addAmbulance` and `addHospital`. Register each unit's stable
      slot with Member 2. Match it to the same slot in the assignment array.
      A unit must be in service and unassigned to be free.
- [ ] Implement `tryDispatch` once for both strategies. A basic unit cannot
      take an advanced case. Rank feasible units by time to patient, adding
      five minutes only for comparing an advanced unit on a basic call. Pick
      the fastest reachable hospital with a free bed. Break ties by lower
      unit ID and lower hospital ID respectively. Check both routes and the
      bed before reserving anything. Return a specific failure reason and
      leave the case pending if infeasible. The caller logs it and continues.
- [ ] Permit diversion only for severity 5 with no free feasible alternative.
      Divert only from a lower-severity case before pickup. Prove the replacement
      feasible first, then transfer or release the bed and requeue the old case
      together. Otherwise preserve the original assignment.
- [ ] Implement `nextTransitionTime` and `processDueTransitions`. Record each
      reached waypoint. At pickup switch legs. At delivery release the unit
      at the hospital, decrement reserved and increment occupied. `freeBeds`
      releases occupied beds only. `setHospitalCapacity` must keep
      `occupied + reserved <= capacity` and all counts nonnegative.
- [ ] Implement `replanAfterRoadChange` and `setAmbulanceInService`. Replan
      affected legs from the last reached location, discarding partial edge
      progress. Before pickup, release the reservation and requeue if the unit
      goes offline or the trip becomes infeasible. After pickup, keep the patient
      with the unit. Pause an offline unit. If a route fails, secure another
      feasible bed before releasing the old one, or hold and retry on relevant
      changes. Resume from the last reached location when safe.

### 4. Events and simulation

- [ ] Implement `loadScenario`, `enqueueEvent`, `peekEvent` and `dequeueEvent`
      with a manual FIFO. Only external events go in the queue.
- [ ] Implement `applyEvent` by calling the owning module. Notify dispatch
      after each road change. Use the same clock rules in both runs.
- [ ] Implement `runSimulation(path, strategy, results)`. Advance to the earlier
      of the FIFO front and `nextTransitionTime()`, ignoring missing times.
      At each minute use this order.

  1. Settle previously scheduled arrivals at waypoints, pickups and deliveries
     through that minute, using lower ambulance ID for simultaneous units.
  2. Apply **all** external events for the minute in file order. Settle any
     immediately due transitions caused by changes before new dispatches.
  3. Request `pendingInOrder` and try each ID once per pass. Skip failures.
     Settle zero-minute travel at the same time. Repeat if a transition or
     reassignment creates another opportunity. Stop when no progress is possible.

When neither clock has a next time, report pending and paused cases with
reasons. Never spin waiting for an event. Confirm the diversion rule, movement
model and simultaneous-event order with the team before integration.

## Scenario format

Read one whitespace-separated record per line. Ignore blank lines and full
lines starting with `#`. Load the map and resources before the first `AT`.
Require nondecreasing event times. Report malformed input with a line number
and stop the run without publishing partial results.

| Record | Meaning |
|---|---|
| `LOCATIONS n` | First line of data. Locations are 0 through n−1. |
| `ROAD from to minutes` | Distinct endpoints, initially open, 0–1,000 minutes, one row per pair |
| `AMBULANCE id location capability` | Initially in service, BASIC or ADVANCED |
| `HOSPITAL id location capacity occupied` | Total and occupied beds, zero reservations |
| `AT t ARRIVE id location severity capability` | New pending case, severity 1–5, 5 most critical |
| `AT t SEVERITY id severity` | Change a waiting case |
| `AT t OFFLINE id` or `AT t ONLINE id` | Change ambulance service status |
| `AT t BLOCK from to` or `AT t REOPEN from to` | Change both directions |
| `AT t COST from to minutes` | Change travel time while preserving block status |
| `AT t FREE_BEDS id count` | Free a positive number of occupied beds |
| `AT t SET_CAPACITY id total` | Set total hospital capacity |

In `scenario.txt`, 0 and 1 are stations A and B, 2 is Market, 3 is Colony,
and 4 and 5 are hospitals H1 and H2. H1 starts with its only bed occupied.
H2 has two free beds.

### Mandatory priority case — expected after implementation

| Minute | Expected decision or transition |
|---:|---|
| 0 | Read E1, E2, the Market–Colony closure and E3 before dispatch. E1 wins the critical tie. A1 is basic and H1 is full, so E1 takes A2 to H2 (7 + 12). |
| 0 | E3 stays pending because A2 is busy on an equal-severity case. Continue to E2. A1 reaches Colony via Market and Station B (4 + 7 + 6), then needs 4 minutes to H2. |
| 7, 17 | A2 picks up E1 at 7. A1 picks up E2 at 17. |
| 19 | E1 arrives at H2. A2 is free, but one bed is occupied and the other is reserved for E2. |
| 20 | Free one occupied H2 bed. A2 can now take E3. |
| 21, 24, 28 | Deliver E2 at 21, pick up E3 at 24 and deliver E3 at 28. |

These are predictions for a future test. Do not hard-code them or report
them as measurements.

## Integration and evaluation

1. Test graph and emergency operations separately, then connect the ID indexes
   and static dispatch. Check both successful and failed reservations.
2. Connect the FIFO and transition clock. Replay the worked case. Exercise every
   event type, including cost increases, reopening, recovery and simultaneous
   changes before and after pickup.
3. Test empty input and empty queues, bad or duplicate IDs, invalid values,
   out-of-order times, full arrays and one past each limit. Include priority
   and route ties, zero-cost roads, unreachable patients or hospitals, full
   beds, incompatible units, diversion and a blocked first request.
4. Run PRIORITY and FCFS on identical fresh datasets of **10, 100 and 1,000**
   emergencies. Change only pending order. Record actual outputs, failures and
   trade-offs, including cases where FCFS does better.

| Metric | Measurement for one strategy run |
|---|---|
| Mean response | Sum of pickup time minus arrival time, divided by cases picked up, in simulated minutes |
| Mean and maximum wait | First assignment minus arrival in simulated minutes. Divide the sum by distinct assigned cases and take the maximum over those same cases. |
| Successfully assigned | Count distinct cases assigned at least once. Report against all arrivals. Reassignment never adds another success. |
| Decision and replanning time | Use `std::chrono::steady_clock` around each ordering/dispatch pass and each separate replanning operation. Exclude file and console I/O. Avoid double counting nested work. Report total microseconds and mean per timed operation. |

Show every denominator and use N/A for empty samples. Also report arrivals,
pickups, deliveries and every unfinished ID with status and reason. For cases
still waiting, show elapsed time since arrival at the final clock separately.
No benchmark results exist yet.
