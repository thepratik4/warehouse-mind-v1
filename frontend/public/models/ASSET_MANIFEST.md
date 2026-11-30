# WarehouseMind 3D Asset Manifest

This directory stores local GLB/glTF 3D assets served statically from `/models/*` by Vite (`frontend/public/models/*`).

All components under `frontend/src/components/scene/models/` automatically probe `/models/...` at runtime via `WarehouseAsset.tsx`:
- When a `.glb` asset is present, `useGLTF` loads, clones, normalizes its bounding box to ground (`y = 0`), enables shadows, and fits it to warehouse cell dimensions.
- When an optional `.glb` asset has not yet been placed, the loader falls back gracefully to detailed procedural industrial meshes so the 3D scene remains fully operational without crashing.

---

## Directory Structure

```text
frontend/public/models/
├── robots/
│   └── robot_model.glb          # Installed
├── warehouse/
│   └── pallet-racking-bay.glb   # Installed
├── equipment/                   # Optional drop-in slots (procedural fallback active)
│   ├── conveyor.glb
│   └── charging_station.glb
├── environment/                 # Optional drop-in slots (procedural fallback active)
│   └── pallet_crate.glb
└── ASSET_MANIFEST.md
```

---

## Asset Inventory & Licenses

| Asset Path | Role in Scene | Status | Title / Author | Source | License |
| --- | --- | --- | --- | --- | --- |
| `/models/robots/robot_model.glb` | Autonomous Mobile Robot (AMR shuttle) rendered in `RobotModel.tsx` & `RobotAgent.tsx` | **Installed** (195 KB) | Warehouse & Logistics Robot Shuttle (`THREE.GLTFExporter r180`) | Project provided / User local catalog | Permissive / Project Asset |
| `/models/warehouse/pallet-racking-bay.glb` | Industrial Pallet Racking Bay rendered in `ShelfModel.tsx` across `'S'` rack cells | **Installed** (1.96 MB) | *Pallet Racking Bay* by `vinish.dev` | `https://vinish.dev/free-3d-models/` | **CC BY 4.0** (`https://creativecommons.org/licenses/by/4.0/`) |
| `/models/equipment/conveyor.glb` | Optional packing/dispatch conveyor belt near drop-off zones (`EquipmentModel.tsx`) | Fallback Active | Recommended: Kenney Conveyor Kit / Quaternius Industrial Pack | `https://kenney.nl/assets/conveyor-kit` | CC0 1.0 |
| `/models/equipment/charging_station.glb` | Optional AMR inductive charging dock (`EquipmentModel.tsx`) | Fallback Active | Recommended: Kenney Industrial / Poly Pizza CC0 props | `https://poly.pizza` | CC0 / CC BY |
| `/models/environment/pallet_crate.glb` | Optional staging crates / perimeter props (`EquipmentModel.tsx`) | Fallback Active | Recommended: Kenney Cargo / Poly Haven industrial props | `https://polyhaven.com/models` | CC0 1.0 |

---

## Ground Alignment & Scaling Notes

1. `robot_model.glb` raw bounds are `[-0.42, -0.18, -0.51]` to `[0.42, 0.42, 0.50]` (`0.84m × 0.60m × 1.01m`). `WarehouseAsset.tsx` shifts the cloned root so `min.y = 0` (wheels rest flush on `y = 0`) and fits horizontal footprint inside `0.78m × 0.78m` for clean `1.0m` cell clearance.
2. `pallet-racking-bay.glb` raw bounds are `[-1.50, 0.00, -0.62]` to `[1.50, 4.60, 0.62]` (`3.00m × 4.60m × 1.24m`). `WarehouseEnvironment.tsx` groups adjacent `'S'` cells into rack bays of 1–3 cells and scales each bay cleanly to span the exact grid footprint without encroaching on navigation aisles.
