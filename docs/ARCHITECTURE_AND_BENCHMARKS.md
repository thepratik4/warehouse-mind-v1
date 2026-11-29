# WarehouseMind — Algorithms, Limitations & Measured Benchmarks

## 1. Navigation & Coordination Algorithms

### 1.1 Configurable 4-Connected A\* (`AStarPathfinder`)
- Operates on the 2D `Warehouse` grid (`Empty`, `PickupStation`, `DropOffStation`, `ChargingStation` traversable; `Wall`, `Shelf`, `TemporaryObstacle` non-traversable).
- Uses an admissible scaled Manhattan heuristic:
  $$h(p, g) = (|p_x - g_x| + |p_y - g_y|) \cdot c_{\min}$$
  where $c_{\min} > 0$ is the minimum configured traversable cell cost (`MovementCostConfig`).
- Deterministic tie-breaking (`fScore`, `hScore`, `y`, `x`) ensures reproducible routes across runs.

### 1.2 Space-Time Reservation Table & Space-Time A\* (`ReservationTable`, `SpaceTimeAStar`)
- Expands search state from 2D `(x, y)` to 3D `(x, y, t)` with 5 transitions per timestep: 4 cardinal moves plus an explicit **Wait-in-place** action.
- Enforces three conflict-free invariants:
  1. **Vertex conflict prevention**: at most one robot may reserve `(x, y)` at timestep `t`.
  2. **Head-on edge-swap prevention**: transition `(u -> v)` during `[t -> t+1]` is rejected if `(v -> u)` is reserved on `[t -> t+1]`.
  3. **Stationary hold protection & O(1) horizon pruning**: idle/settled robots hold their cell indefinitely (`StationaryHold`); `SpaceTimeAStar` prunes unreachable goals held indefinitely within the horizon in O(1).

### 1.3 Dynamic Obstacle Lookahead & Congestion-Aware Pathfinding
- **Lookahead obstacle detection**: each tick, `SimulationEngine` scans `obstacleLookaheadSteps` (default `3`) ahead along active routes. If any cell became non-traversable, it records an `ObstacleDetected` event and triggers immediate route recalculation.
- **Sliding-window cell traffic & congestion detection**: per-cell traffic density decays exponentially (`0.85x` per step) and increases on occupancy (`+0.75` moving, `+1.75` waiting/blocked). Cells crossing `congestionAlertThreshold` (`2.5`) emit `CongestionDetected` events and appear as live hotspots.
- **Congestion-aware routing**: `SpaceTimeAStar` adds `traffic(cell) * congestionPenaltyWeight` (`0.75`) to candidate move costs while preserving heuristic admissibility.

### 1.4 Priority-Based Intersection Management & Deadlock Recovery
- **Priority scoring** (`Robot::priorityScore()`):
  $$\text{score} = 100{,}000 \cdot \text{urgency} + 1{,}000 \cdot \text{waitingSteps} + \max(0, 1000 - d_{\text{Manhattan}})$$
  with deterministic `RobotId` tie-breaking.
- **Intersection arbitration**: cells with `>= 3` traversable neighbors (`Warehouse::isIntersection`) grant entry to the highest-priority contender and hold lower-priority contenders (`IntersectionArbitrated`).
- **Deadlock detection & recovery**:
  - Builds a directed **Wait-For Graph** across waiting/blocked robots (scanning along ideal spatial paths to locate blockers) and runs 3-color DFS cycle detection plus stalled-cluster timeout checks.
  - Selects the lowest-priority reachable robot as `activeYielder`, routes it to the nearest off-corridor pull-off cell (`findYieldCell`), re-plans the winner through the cleared corridor, and restores the yielder's original destination (unless it was idle on the winner's actual goal).

### 1.5 Autonomous Order Scheduling & Charging (`Order`, `TaskScheduler`)
- Strict order lifecycle: `Created -> Queued -> Assigned -> Picking -> Delivering -> Completed`.
- Matches prioritized orders to the nearest available idle robot minimizing `distToPickup + workloadPenalty * completedOrders + batteryPenalty * (100 - battery)`.
- **Battery sufficiency guard**: rejects robots whose battery is below `(d_pickup + d_dropoff + d_nearest_charger) * drainPerCell + safetyReserve`.
- **Charging & fault recovery**: dispatches low-battery robots to the nearest uncontested `ChargingStation`, reroutes mid-flight if a targeted charger becomes blocked (`ChargingStationBlocked`), and automatically reassigns orders if a robot becomes unavailable or remains `Blocked` past `blockedReassignThreshold`.

---

## 2. Known Limitations

1. **Prioritized Planning vs. Optimal MAPF (CBS)**: Sequential prioritized `SpaceTimeAStar` is fast and scales linearly per planning call, but is not globally optimal or complete in tightly coupled 1-lane mazes without passing bays (unlike Conflict-Based Search).
2. **Discrete 4-Connected Grid & Unit Footprint**: Robots occupy one discrete cell per timestep without continuous kinematics, acceleration ramps, or diagonal motion.
3. **Mixed-Speed Synchronization**: Changing robot speeds away from `1.0` cells/step introduces fractional movement accumulation (`moveProgress`), which relies on runtime conflict arbitration rather than multi-speed space-time reservation slots.
4. **High Fleet Saturation Near Stations**: When excess idle robots cluster near `PickupStation`/`DropOffStation` zones (as seen in `30x30_fleet_20` below), wait/replan and deadlock recovery overhead increases sharply because idle robots occupy transit approaches until yielded.

---

## 3. Reproducible Benchmark Results

Measured with `warehousemind_benchmark` (Release build, GCC 13.2.0 `-O3 -std=c++20`):

### Fleet Size Scaling (`30x30` `warehouse_30x30.map`, 12 orders, max 260 steps)

| Benchmark | Fleet | Steps | Orders | Avg Time | Util % | Avg Dist | Waits | Replans | CongEv | DlRes | Collisions | Wall (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `30x30_fleet_5` | 5 | 197 | 12/12 | 95.2s | 77.7% | 131.2 | 123 | 17 | 16 | 8 | 0 | 23.63 |
| `30x30_fleet_10` | 10 | 260 | 8/12 | 58.0s | 55.6% | 74.2 | 725 | 434 | 132 | 231 | 0 | 50.49 |
| `30x30_fleet_20` | 20 | 260 | 7/12 | 48.6s | 31.5% | 34.4 | 962 | 488 | 126 | 251 | 0 | 102.60 |
| `30x30_20_no_cong` | 20 | 260 | 7/12 | 48.0s | 31.4% | 34.0 | 963 | 479 | 116 | 246 | 0 | 78.66 |

### Warehouse Configuration Scenarios (120 steps each)

| Scenario | Fleet | Steps | Orders | Avg Time | Util % | Avg Dist | Waits | Replans | CongEv | DlRes | Collisions | Wall (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `standard_30x30` | 6 | 120 | 10/34 | 53.0s | 97.2% | 98.7 | 118 | 39 | 22 | 21 | 0 | 1767.45 |
| `high_density_20` | 20 | 120 | 12/72 | 55.8s | 97.2% | 65.0 | 1046 | 170 | 103 | 103 | 0 | 3739.04 |
| `bottleneck_crossroads` | 8 | 120 | 7/54 | 48.0s | 98.6% | 64.6 | 436 | 140 | 49 | 79 | 0 | 755.60 |
| `charging_stress` | 6 | 120 | 9/47 | 35.2s | 79.4% | 61.2 | 220 | 105 | 35 | 36 | 0 | 6.00 |

All runs recorded **0 vertex collisions and 0 edge-swap collisions** via post-step position and transition verification.

To reproduce:
```bash
cmake --build build --target warehousemind_benchmark
./build/warehousemind_benchmark
```
