# WarehouseMind

A modular, production-quality C++20 multi-agent autonomous warehouse simulation engine with pybind11 Python bindings and a FastAPI REST/WebSocket control plane.

## Core Capabilities

- **Frontend-independent C++20 core** (`warehousemind_core`) with clean SOLID boundaries.
- **Configurable 2D warehouse grid** loaded from ASCII `.map` files or constructed programmatically (`WarehouseConfig`, `Warehouse`).
- **7 cell types**: Empty floor (`.`), Wall (`#`), Shelf (`S`), Pickup station (`P`), Drop-off station (`D`), Charging station (`C`), and Temporary obstacle (`X`).
- **A\* & Space-Time A\* navigation** (`IPathfinder`, `AStarPathfinder`, `ReservationTable`, `SpaceTimeAStar`) preventing vertex collisions and head-on edge swapping across fleets of 20+ robots, with Wait-For deadlock detection and priority-based yielding/replanning.
- **Autonomous Order Scheduling** (`Order`, `TaskScheduler`) supporting `Created -> Queued -> Assigned -> Picking -> Delivering -> Completed`, battery sufficiency checks, charging station selection, task reassignment on robot unavailability, and live statistics.
- **Python Bindings (`warehousemind_py`) & FastAPI Backend (`backend/app/main.py`)** exposing REST control endpoints and real-time `WS /ws/simulation` updates without rewriting simulation algorithms in Python.

---

## 1. Build the C++ Engine, Tests, and Python Bindings

### Prerequisites
- CMake >= 3.20
- C++20 compiler (GCC 13+, Clang 15+, or MSVC 19.3+)
- Python 3.10+ with `pybind11` (`pip install -r backend/requirements.txt`)

### Configure & Compile (C++ + pybind11)

```bash
pip install -r backend/requirements.txt
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

*(On Windows with Strawberry/MinGW GCC, specify `-G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++` if needed.)*

This produces:
- `build/warehousemind_app` (standalone C++ demo executable)
- `build/warehousemind_benchmark` (reproducible fleet & scenario benchmark runner)
- `build/tests/warehousemind_tests` (GoogleTest C++ suite)
- `build/python/warehousemind_py.*` (compiled C++ Python extension module)

See [docs/ARCHITECTURE_AND_BENCHMARKS.md](docs/ARCHITECTURE_AND_BENCHMARKS.md) for algorithm details, limitations, and measured benchmark results.

---

## 2. Run C++ and Python Integration Tests

```bash
# Run all C++ GoogleTest tests
ctest --test-dir build --output-on-failure

# Run standalone C++ demo (console visualization, 5/10/20-robot benchmarks, continuous orders)
./build/warehousemind_app

# Run Python binding & FastAPI integration tests
pytest tests/python -v
```

---

## 3. Launch the FastAPI Backend

```bash
uvicorn backend.app.main:app --host 0.0.0.0 --port 8000 --reload
```

Interactive OpenAPI documentation is available at `http://localhost:8000/docs`.

---

## 4. Launch the 3D Digital Twin Frontend (React + Three.js / R3F)

```bash
cd frontend
npm install
npm run dev
```

Open `http://localhost:5173`. Vite automatically proxies `/api` and `/ws` to `http://127.0.0.1:8000`.

### Key Endpoints

- `POST /api/simulation/create` — Create/reconfigure simulation from map file, ASCII lines, or dimensions
- `POST /api/warehouse/load` — Load a warehouse layout
- `POST /api/simulation/start` — Start background simulation loop (optional `speed_hz`)
- `POST /api/simulation/pause` / `POST /api/simulation/resume` — Pause or resume execution
- `POST /api/simulation/step` — Advance by `N` timesteps synchronously
- `POST /api/simulation/reset` — Reset simulation to timestep 0
- `POST /api/simulation/speed` — Configure simulation speed (`speed_hz`)
- `POST /api/robots` / `GET /api/robots` — Spawn robots and inspect robot states
- `POST /api/orders` / `POST /api/orders/generate` / `GET /api/orders` — Create, generate, and inspect orders
- `GET /api/simulation/state` — Full JSON state snapshot
- `GET /api/metrics` — Collision, deadlock, and scheduler performance metrics
- `WS /ws/simulation` — Real-time WebSocket stream of JSON simulation snapshots
