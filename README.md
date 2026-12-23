# Smart Emergency Response and Ambulance Dispatch System

CSC211 Data Structures Lab · COMSATS University Islamabad · Fall 2026

This C++11 classroom simulation compares priority dispatch with first come,
first served (FCFS). It uses synthetic emergencies, a road network, ambulances
and hospital beds. Each strategy starts from a fresh copy of the same scenario.
The console shows assignments, routes, changes, waiting reasons and results.
Use this program for coursework only.

## Build and run

From the directory containing the nine project files, build with GCC on Linux
or MinGW-w64 on Windows.

```sh
g++ -std=c++11 main.cpp graph.cpp emergency.cpp dispatch.cpp simulation.cpp -o ambulance
```

| Input | Linux | Windows PowerShell |
|---|---|---|
| Included example | `./ambulance` | `.\ambulance.exe` |
| Another file | `./ambulance test.txt` | `.\ambulance.exe test.txt` |
| Comparison only | `./ambulance test.txt --summary` | `.\ambulance.exe test.txt --summary` |

The default view starts with ambulance bases and hospital bed availability.
The timeline shows the minute of every event. A blank Case column means the
event concerns a road or resource. Each dispatch lists the ambulance,
destination and total travel time, followed by the route and minutes for
each leg.
The final table compares PRIORITY and FCFS side by side. Patient times are
in minutes and the program's processing times are in microseconds.

Use `--summary` with or without a file to hide both timelines and individual
unfinished cases. The table still counts skipped events and patients on
board when present. Use the default view to see individual reasons.

The default path is `scenario.txt` in the current working directory. Provide
at most one file path. Unreadable files, invalid input and processing errors
produce a nonzero exit code. A valid scenario may end with unfinished cases
if no further event or trip can change their status.

## Check the Islamabad example

The example uses real place names. Ambulance bases, road links, travel times,
closures and bed counts are simulated for this exercise.

| Location ID | Display name | Role in the simulation |
|---:|---|---|
| 0 | G-9 | A1 starts here with basic capability |
| 1 | I-9 | A2 starts here with advanced capability |
| 2 | G-8 | E1 needs an advanced ambulance |
| 3 | I-8 | E2 needs a basic ambulance and E3 needs an advanced one |
| 4 | PIMS | H1, [Pakistan Institute of Medical Sciences](https://www.pims.gov.pk/contact.php), G-8/3, starts full |
| 5 | Shifa | H2, [Shifa International Hospital](https://shifa.com.pk/contact-us), H-8/4, starts with two free beds |

| Case | Ambulance | Route to patient | Route to hospital | Assigned | Picked up | Delivered |
|---|---|---|---|---:|---:|---:|
| E1 | A2 | I-9 → G-8 | G-8 → Shifa | 0 | 7 | 19 |
| E2 | A1 | G-9 → G-8 → I-9 → I-8 | I-8 → Shifa | 0 | 17 | 21 |
| E3 | A2 | Shifa → I-8 | I-8 → Shifa | 20 | 24 | 28 |

At minute 0, `AT 0 BLOCK 2 3` closes the direct link between G-8 and I-8 in
both directions. Other roads remain open. A1 reaches I-8 via G-8 and I-9,
taking 4 + 7 + 6 = 17 minutes instead of the usual 9. E1 wins the
critical tie by ID and takes the only advanced ambulance. PRIORITY then
checks E3, leaves it waiting and sends A1 to E2 along the detour. FCFS checks
E2 before E3. Both strategies produce the times above.

At minute 19, A2 is free. One H2 bed is occupied and the other is reserved
for E2, so E3 still waits. At minute 20, H2 frees a bed and A2 leaves for E3.

Both runs finish at minute 28 with **3 of 3 delivered and 0 pending**.
Mean response is 48 / 3 = 16 minutes. Mean wait is 20 / 3 ≈ 6.67 minutes
and maximum wait is 20 minutes. Execution time varies by run.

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
and prior instructor approval.** The table shows the planned workload for a
group of four.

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

## How the modules work together

- `main.cpp` calls `runSimulation` for PRIORITY, then FCFS. Each call reloads
  the input. `resetSimulation` clears the clock, external queue, graph, case
  records, ID indexes, ambulances, hospitals, trips and measurements.
- `common.h` defines the records, functions and limits. IDs are positive and
  unique within each type. E1, A1 and H1 can share the number 1. Locations
  and array slots start at 0. Missing lookups return `nullptr` or `NONE`
  (−1). Invalid priorities return `NO_KEY`. A failed route has length 0.
- `graph.cpp` stores two linked adjacency entries per undirected road.
  `shortestPath` uses Dijkstra's algorithm with a manual min-heap, skips
  blocked roads and returns both endpoints. A trip to the same location
  takes zero minutes. Equal distances favor the lower location index in the
  heap and keep the first predecessor. Confirm Dijkstra coverage with the
  instructor, since Lab 11 names the algorithm without a worked example.
- `emergency.cpp` keeps packed records, a manual max-heap and separate
  chained hash indexes for emergency and ambulance IDs. `pendingInOrder`
  returns an ordered snapshot. `setEmergencyStatus` records the first
  assignment, pickup and delivery. A requeued case keeps its original times.
- `dispatch.cpp` owns the ambulances, hospital beds and one trip slot per
  unit. `tryDispatch` checks both routes and capacity before reserving a bed.
  `nextTransitionTime` and `processDueTransitions` track movement separately
  from the external queue.
- `simulation.cpp` reads and applies events, advances the clock, retries
  waiting cases and reports results. The circular FIFO supports constant-time
  enqueue, peek and dequeue.

### Decision rules

PRIORITY takes the highest `10 * severity - arrivalTime` plus 100,000 for
severity 5. The latest critical arrival scores 50, above the largest
noncritical score of 40. FCFS uses earliest arrival. Both break ties by lower
emergency ID and continue past a case that cannot be assigned.

1. Choose a compatible, reachable, free ambulance with the lowest travel time
   to the patient. A basic unit cannot serve an advanced case. Add five
   minutes to an advanced unit's score on a basic call for comparison only.
   The lower ambulance ID wins a tie.
2. Choose the fastest reachable hospital with a bed from the patient's
   location. The lower hospital ID wins a tie. Free beds equal capacity
   minus occupied and reserved beds.
3. A severity-5 case with no feasible free unit may divert a unit from a
   lower-severity case before pickup. The replacement must be feasible. The
   displaced case returns to pending.
4. At delivery the unit becomes free at the hospital and the reserved bed
   becomes occupied. Only `FREE_BEDS` releases occupied beds. Capacity
   cannot fall below occupied plus reserved beds.

These decisions are greedy. A locally fastest choice can leave a later case
waiting longer.

### Clock and interruptions

The clock advances to the next external event or scheduled trip transition.
At each simulated minute the program follows this order.

1. Complete due waypoints, pickups and deliveries. Lower ambulance ID wins
   ties between simultaneous trips.
2. Apply all external events for that minute in file order. Retry held trips
   and complete any newly due transitions before assigning waiting cases.
3. Try the ordered pending cases. Process zero-minute travel and repeat
   after successful assignments until no further progress is possible.

A road change recalculates affected legs from the last reached location.
Partial progress on the affected road is discarded. Before pickup, an
infeasible trip or an offline unit releases its reservation and requeues
the case. After pickup the patient stays on board. An offline unit pauses.
A unit without a hospital route keeps its reservation until it can resume
or secure a replacement bed. Reopening a road, restoring service or making
a bed available can restart a held trip. If changing hospitals frees a bed
for another held patient, the program retries that trip in the same minute.

## Scenario format

Read one whitespace-separated record per line. Ignore blank lines and full
lines starting with `#`. Load the map and resources before the first `AT`.
Keep event times in nondecreasing order. A malformed record produces a line
number. An event that fails during the run produces a simulated time.

Use uppercase keywords and unsigned integers of at most six digits for numeric
fields. Names can contain spaces. The limits
are 64 locations, 512 roads, 64 ambulances, 32 hospitals, 1,000 emergencies
and 5,000 external events. Event times range from 0 through 100,000 minutes.
Trips can finish later.

| Record | Meaning |
|---|---|
| `LOCATIONS n` | First line of data. Locations are 0 through n−1. |
| `CITY name` | Optional city shown in the report, up to 40 characters |
| `LOCATION id name` | Optional location label of up to 32 characters. Add a vertical bar and a full hospital name of up to 52 characters for the opening list. |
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

For example, `LOCATION 5 Shifa | Shifa International Hospital, H-8/4`
uses Shifa on routes. Enter names after `LOCATIONS` and before the first
`AT`. Keep the numeric IDs in roads, resources and events. Existing files
without names still work.

### When an event no longer applies

Both strategies read the same events in the same order. Each checks the
state at the time of the event, after due trips and earlier events at that
minute. The following conditions produce a `Skipped` message with the time,
target, requested value and reason. The whole change is skipped once, with
no partial update or later retry. Processing continues with the next event.

| Event | Skip when |
|---|---|
| `SEVERITY` | The case is assigned, on board or delivered. A case returned to pending can be updated again. |
| `FREE_BEDS` | The hospital has fewer occupied beds than requested. Reservations cannot be freed. |
| `SET_CAPACITY` | The new total would be below occupied plus reserved beds. Equality is allowed. |

Unknown IDs, including cases that have yet to arrive, still stop the run.
So do duplicate arrivals, severities outside 1–5, nonpositive release counts,
negative capacities, malformed records and out-of-order times.

### Check different outcomes on the same input

```text
LOCATIONS 3
ROAD 0 1 2
ROAD 0 2 5
AMBULANCE 1 0 BASIC
HOSPITAL 1 1 1 0
HOSPITAL 2 2 1 0
AT 0 ARRIVE 1 1 1 BASIC
AT 0 ARRIVE 2 2 4 BASIC
AT 1 SEVERITY 1 3
AT 1 SEVERITY 2 2
AT 1 SET_CAPACITY 1 0
AT 1 SET_CAPACITY 2 0
AT 2 FREE_BEDS 1 1
AT 2 SET_CAPACITY 1 1
AT 2 SET_CAPACITY 2 1
AT 5 FREE_BEDS 2 1
```

PRIORITY sends A1 to E2 first. It skips E2's severity change, the capacity
reduction at H2 and the bed release at H1. FCFS sends A1 to E1 first and
skips E1's severity change, the capacity reduction at H1 and the bed release
at H2. The second patient reaches the hospital at minute 12 under PRIORITY
and minute 9 under FCFS.

For a larger test, choose N = 10, 100 or 1,000. Before the first minute-1
event, add `AT 0 ARRIVE i 0 s BASIC` for each ID i from 3 through N in order,
using severity `s = 1 + (i % 3)`. Append `AT 5 SET_CAPACITY 1 N` after the
last line. Substitute the actual numbers in the file. Each strategy should
skip the same three changes as in its two-case run, deliver all N patients
and finish at minute `4 * N + 4`.

### Reproduce a hospital change

Save this example separately as `test.txt` and run it with the file argument.

```text
LOCATIONS 4
ROAD 0 1 3
ROAD 1 2 4
ROAD 1 3 6
AMBULANCE 1 0 BASIC
HOSPITAL 1 2 1 0
HOSPITAL 2 3 1 1
AT 0 ARRIVE 1 1 3 BASIC
AT 5 BLOCK 1 2
AT 7 FREE_BEDS 2 1
```

A1 picks up E1 at minute 3. The road to H1 closes at minute 5 while H2 is
full. The patient stays on board. A bed opens at H2 at minute 7 and the
ambulance reaches H2 at minute 13. Change only the last line to check
the following outcomes.

| Last line | Expected result |
|---|---|
| `AT 7 SET_CAPACITY 2 2` | Delivery to H2 at minute 13 |
| `AT 7 REOPEN 1 2` | Delivery to H1 at minute 11 |
| Omit the last line | E1 remains on board and the simulation stops at minute 5 |

## Results and testing

| Metric | Definition |
|---|---|
| Mean response | Sum of pickup minus arrival times, divided by the number picked up |
| Mean and maximum wait | First assignment minus arrival, using only distinct cases ever assigned |
| Assigned | Distinct cases assigned at least once, divided by all arrivals |
| Pending | Cases with status `PENDING` at the final minute. The report lists unfinished cases individually, including patients on board. |
| Decision and replanning time | Total elapsed microseconds and mean per timed operation using `std::chrono::steady_clock` |

The simulated times are in minutes. Empty averages display `N/A`. The timer
covers nonempty dispatch passes and road or service changes in dispatch.
It includes formatting the buffered messages. File reading, console writes
and ordinary transition processing, including retries during transitions,
are outside those timings.

When testing, replay the same data under both orders. Include empty queues,
invalid IDs, tied priorities, equal-cost routes, unreachable cases, full
hospitals, incompatible units, zero-minute travel, diversion before pickup,
service interruptions and simultaneous events. Compare runs of 10, 100 and
1,000 requests using the same map and resources for each pair. Keep the
actual inputs and measured outputs with the team's test evidence.
