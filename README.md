# WarehouseMind

A modular, production-quality C++20 multi-agent autonomous warehouse simulation engine.

## Features

- **Frontend-independent C++20 core library** (`warehousemind_core`) with clean SOLID boundaries.
- **Configurable 2D warehouse grid** loaded from ASCII `.map` files or built programmatically (`WarehouseConfig`, `Warehouse`).
- **7 cell types**: Empty floor (`.`), Wall (`#`), Shelf (`S`), Pickup station (`P`), Drop-off station (`D`), Charging station (`C`), and Temporary obstacle (`X`).
- **A\* pathfinding** (`IPathfinder` / `AStarPathfinder`) with deterministic tie-breaking, obstacle avoidance, occupancy awareness, and explicit invalid/inaccessible destination reporting.
- **Autonomous `Robot` model** with unique strongly-typed ID, position, destination, route waypoints, battery model, movement speed (cells/second), and status state machine.
- **Timestep-driven `SimulationEngine`** with occupancy enforcement, dynamic obstacle replanning, and observer hooks (`ISimulationObserver`).

## Build & Run

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

Run the 30x30 warehouse demonstration:

```bash
./build/warehousemind_app
# Or specify a custom map:
./build/warehousemind_app --map config/warehouse_30x30.map
```
