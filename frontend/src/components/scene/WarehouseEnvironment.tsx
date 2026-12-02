import { Line } from "@react-three/drei";
import { useEffect, useMemo, useRef } from "react";
import * as THREE from "three";
import type { ThreeEvent } from "@react-three/fiber";
import type { WarehouseState } from "../../types/simulation";
import { EquipmentModel } from "./models/EquipmentModel";
import { ShelfModel } from "./models/ShelfModel";

export interface SceneLayers {
  grid: boolean;
  paths: boolean;
  zones: boolean;
  shelves: boolean;
  congestion: boolean;
  labels: boolean;
}

interface WarehouseEnvironmentProps {
  warehouse: WarehouseState;
  layers: SceneLayers;
  interactionMode: "inspect" | "obstacle" | "spawn";
  onCellClick?: (x: number, y: number, cellChar: string) => void;
  onBackgroundClick?: () => void;
}

export function gridToWorld(
  x: number,
  y: number,
  width: number,
  height: number,
  elevation = 0
): [number, number, number] {
  return [x - (width - 1) / 2, elevation, y - (height - 1) / 2];
}

interface ZoneBounds {
  id: string;
  label: string;
  color: string;
  minX: number;
  maxX: number;
  minY: number;
  maxY: number;
}

interface RackBayDescriptor {
  id: string;
  position: [number, number, number];
  cellSpan: number;
  rotationY: number;
}

function computeZoneBoxes(
  coords: [number, number][],
  idPrefix: string,
  label: string,
  color: string
): ZoneBounds[] {
  if (coords.length === 0) return [];
  const visited = new Set<number>();
  const zones: ZoneBounds[] = [];

  for (let i = 0; i < coords.length; i += 1) {
    if (visited.has(i)) continue;
    visited.add(i);
    const queue = [coords[i]];
    let minX = coords[i][0];
    let maxX = coords[i][0];
    let minY = coords[i][1];
    let maxY = coords[i][1];

    while (queue.length > 0) {
      const [cx, cy] = queue.shift()!;
      for (let j = 0; j < coords.length; j += 1) {
        if (visited.has(j)) continue;
        const [nx, ny] = coords[j];
        if (Math.abs(cx - nx) + Math.abs(cy - ny) <= 5) {
          visited.add(j);
          queue.push(coords[j]);
          minX = Math.min(minX, nx);
          maxX = Math.max(maxX, nx);
          minY = Math.min(minY, ny);
          maxY = Math.max(maxY, ny);
        }
      }
    }

    zones.push({
      id: `${idPrefix}-${zones.length}`,
      label,
      color,
      minX,
      maxX,
      minY,
      maxY,
    });
  }
  return zones;
}

/**
 * Groups adjacent `'S'` cells into compact 1-3 cell bays so `pallet-racking-bay.glb` preserves
 * realistic 3D proportions while remaining strictly confined inside shelf cell boundaries.
 */
function buildRackBays(rows: string[], width: number, height: number): RackBayDescriptor[] {
  const consumed = Array.from({ length: height }, () => Array<boolean>(width).fill(false));
  const bays: RackBayDescriptor[] = [];

  const isShelf = (x: number, y: number) =>
    y >= 0 && y < height && x >= 0 && x < width && (rows[y]?.[x] ?? ".") === "S" && !consumed[y][x];

  for (let y = 0; y < height; y += 1) {
    for (let x = 0; x < width; x += 1) {
      if (!isShelf(x, y)) continue;

      // Prefer horizontal run when shelf has an adjacent horizontal shelf neighbor
      if (isShelf(x + 1, y)) {
        let span = 1;
        while (span < 3 && isShelf(x + span, y)) {
          span += 1;
        }
        for (let k = 0; k < span; k += 1) consumed[y][x + k] = true;
        const centerX = x + (span - 1) / 2;
        bays.push({
          id: `rack-h-${x}-${y}-${span}`,
          position: gridToWorld(centerX, y, width, height, 0),
          cellSpan: span,
          rotationY: 0,
        });
      } else if (isShelf(x, y + 1)) {
        // Vertical aisle rack: orient bay along Z axis
        let span = 1;
        while (span < 3 && isShelf(x, y + span)) {
          span += 1;
        }
        for (let k = 0; k < span; k += 1) consumed[y + k][x] = true;
        const centerY = y + (span - 1) / 2;
        bays.push({
          id: `rack-v-${x}-${y}-${span}`,
          position: gridToWorld(x, centerY, width, height, 0),
          cellSpan: span,
          rotationY: Math.PI / 2,
        });
      } else {
        consumed[y][x] = true;
        bays.push({
          id: `rack-s-${x}-${y}`,
          position: gridToWorld(x, y, width, height, 0),
          cellSpan: 1,
          rotationY: 0,
        });
      }
    }
  }

  return bays;
}

export function WarehouseEnvironment({
  warehouse,
  layers,
  interactionMode,
  onCellClick,
  onBackgroundClick,
}: WarehouseEnvironmentProps) {
  const { width, height, rows } = warehouse;
  const maxCells = Math.max(1, width * height);

  const parsedCells = useMemo(() => {
    const walls: [number, number][] = [];
    const pickups: [number, number][] = [];
    const dropOffs: [number, number][] = [];
    const chargers: [number, number][] = [];
    const obstacles: [number, number][] = [];
    const aisleStripes: [number, number][] = [];

    for (let y = 0; y < height; y += 1) {
      const row = rows[y] ?? "";
      let rowHasShelf = false;
      for (let x = 0; x < width; x += 1) {
        const ch = row[x] ?? ".";
        if (ch === "#") walls.push([x, y]);
        else if (ch === "S") rowHasShelf = true;
        else if (ch === "P") pickups.push([x, y]);
        else if (ch === "D") dropOffs.push([x, y]);
        else if (ch === "C") chargers.push([x, y]);
        else if (ch === "X") obstacles.push([x, y]);
      }

      if (!rowHasShelf && y > 0 && y < height - 1) {
        const prevHasShelf = (rows[y - 1] ?? "").includes("S");
        const nextHasShelf = (rows[y + 1] ?? "").includes("S");
        if (prevHasShelf || nextHasShelf) {
          for (let x = 1; x < width - 1; x += 1) {
            if ((row[x] ?? ".") === ".") {
              aisleStripes.push([x, y]);
            }
          }
        }
      }
    }

    const rackBays = buildRackBays(rows, width, height);
    const zones: ZoneBounds[] = [
      ...computeZoneBoxes(pickups, "pickup", "PICKUP", "#15803d"),
      ...computeZoneBoxes(dropOffs, "dropoff", "DROPOFF", "#0d7480"),
      ...computeZoneBoxes(chargers, "charger", "CHARGING", "#b45309"),
    ];

    // Place non-obstructing dispatch conveyors along the exterior apron outside drop-off zones
    const conveyorZones = zones.filter((z) => z.id.startsWith("dropoff"));
    const apronConveyors: { id: string; pos: [number, number, number]; rotY: number }[] =
      conveyorZones.map((zone, idx) => {
        const cx = (zone.minX + zone.maxX) / 2;
        const nearBottom = zone.maxY >= height / 2;
        const apronZ = nearBottom ? height - 0.15 : -0.85;
        return {
          id: `apron-conveyor-${idx}`,
          pos: gridToWorld(cx, apronZ, width, height, 0),
          rotY: 0,
        };
      });

    // Place staging pallet crates along rear perimeter apron
    const stagingCrates: { id: string; pos: [number, number, number]; rotY: number }[] = [
      { id: "apron-crate-1", pos: gridToWorld(1.5, -0.95, width, height, 0), rotY: 0.12 },
      { id: "apron-crate-2", pos: gridToWorld(width - 2.5, -0.95, width, height, 0), rotY: -0.2 },
    ];

    return {
      walls,
      pickups,
      dropOffs,
      chargers,
      obstacles,
      aisleStripes,
      rackBays,
      zones,
      apronConveyors,
      stagingCrates,
    };
  }, [height, rows, width]);

  const wallRef = useRef<THREE.InstancedMesh>(null);
  const wallCapRef = useRef<THREE.InstancedMesh>(null);
  const pickupRef = useRef<THREE.InstancedMesh>(null);
  const dropOffRef = useRef<THREE.InstancedMesh>(null);
  const chargerPadRef = useRef<THREE.InstancedMesh>(null);
  const obstacleBaseRef = useRef<THREE.InstancedMesh>(null);
  const obstaclePostRef = useRef<THREE.InstancedMesh>(null);
  const aisleRef = useRef<THREE.InstancedMesh>(null);
  const congestionRef = useRef<THREE.InstancedMesh>(null);

  useEffect(() => {
    const dummy = new THREE.Object3D();

    const applyInstances = (
      mesh: THREE.InstancedMesh | null,
      coords: [number, number][],
      elevation: number
    ) => {
      if (!mesh) return;
      coords.forEach(([x, y], index) => {
        const [wx, wy, wz] = gridToWorld(x, y, width, height, elevation);
        dummy.position.set(wx, wy, wz);
        dummy.scale.set(1, 1, 1);
        dummy.updateMatrix();
        mesh.setMatrixAt(index, dummy.matrix);
      });
      mesh.count = coords.length;
      mesh.instanceMatrix.needsUpdate = true;
    };

    applyInstances(wallRef.current, parsedCells.walls, 0.56);
    applyInstances(wallCapRef.current, parsedCells.walls, 1.15);
    applyInstances(pickupRef.current, parsedCells.pickups, 0.018);
    applyInstances(dropOffRef.current, parsedCells.dropOffs, 0.018);
    applyInstances(chargerPadRef.current, parsedCells.chargers, 0.018);
    applyInstances(obstacleBaseRef.current, parsedCells.obstacles, 0.06);
    applyInstances(obstaclePostRef.current, parsedCells.obstacles, 0.34);
    applyInstances(aisleRef.current, parsedCells.aisleStripes, 0.008);

    const congestedCoords: [number, number][] = (warehouse.congested_cells ?? []).map((c) => [
      c.position.x,
      c.position.y,
    ]);
    applyInstances(congestionRef.current, congestedCoords, 0.022);
  }, [height, parsedCells, warehouse.congested_cells, width]);

  const handleFloorClick = (event: ThreeEvent<MouseEvent>) => {
    event.stopPropagation();
    const gx = Math.round(event.point.x + (width - 1) / 2);
    const gz = Math.round(event.point.z + (height - 1) / 2);
    if (gx < 0 || gx >= width || gz < 0 || gz >= height) {
      return;
    }
    if (interactionMode === "inspect") {
      onBackgroundClick?.();
      return;
    }
    const cellChar = rows[gz]?.[gx] ?? ".";
    onCellClick?.(gx, gz, cellChar);
  };

  const gridSize = Math.max(width, height);

  return (
    <group key={`${width}x${height}`}>
      {/* Exterior warehouse facility concrete apron */}
      <mesh
        rotation={[-Math.PI / 2, 0, 0]}
        position={[0, -0.005, 0]}
        receiveShadow
        onClick={handleFloorClick}
      >
        <planeGeometry args={[width + 5, height + 5]} />
        <meshStandardMaterial color="#dce4e8" roughness={0.92} metalness={0.04} />
      </mesh>

      {/* Main interior Frost & Slate concrete deck */}
      <mesh
        rotation={[-Math.PI / 2, 0, 0]}
        position={[0, 0.003, 0]}
        receiveShadow
        onClick={handleFloorClick}
      >
        <planeGeometry args={[width, height]} />
        <meshStandardMaterial color="#f2f5f7" roughness={0.78} metalness={0.05} />
      </mesh>

      {/* Safety perimeter floor stripe around operational floor */}
      <Line
        points={[
          [-width / 2 + 0.55, 0.014, -height / 2 + 0.55],
          [width / 2 - 0.55, 0.014, -height / 2 + 0.55],
          [width / 2 - 0.55, 0.014, height / 2 - 0.55],
          [-width / 2 + 0.55, 0.014, height / 2 - 0.55],
          [-width / 2 + 0.55, 0.014, -height / 2 + 0.55],
        ]}
        color="#d97706"
        lineWidth={1.6}
        transparent
        opacity={0.7}
      />

      {/* Clean horizontal aisle transit lane markings */}
      <instancedMesh ref={aisleRef} args={[undefined, undefined, maxCells]} receiveShadow>
        <boxGeometry args={[0.92, 0.004, 0.24]} />
        <meshStandardMaterial color="#e4eaee" roughness={0.85} metalness={0.04} />
      </instancedMesh>

      {/* Optional structural grid overlay */}
      {layers.grid && (
        <gridHelper
          args={[gridSize, gridSize, "#c6d0d5", "#e2e8eb"]}
          position={[0, 0.012, 0]}
        />
      )}

      {/* Architectural perimeter concrete walls + slate coping cap */}
      <instancedMesh
        ref={wallRef}
        args={[undefined, undefined, maxCells]}
        castShadow
        receiveShadow
      >
        <boxGeometry args={[0.96, 1.12, 0.96]} />
        <meshStandardMaterial color="#cfd8dc" roughness={0.78} metalness={0.08} />
      </instancedMesh>
      <instancedMesh ref={wallCapRef} args={[undefined, undefined, maxCells]} receiveShadow>
        <boxGeometry args={[0.99, 0.08, 0.99]} />
        <meshStandardMaterial color="#5d6b72" roughness={0.5} metalness={0.32} />
      </instancedMesh>

      {/* High-detail 3D GLB pallet racking bays across `'S'` shelf cells */}
      {layers.shelves &&
        parsedCells.rackBays.map((bay) => (
          <ShelfModel
            key={bay.id}
            position={bay.position}
            cellSpan={bay.cellSpan}
            rotationY={bay.rotationY}
          />
        ))}

      {/* Zone perimeter outlines & floor dock pads (Pickup=Green, Dropoff=Blue, Charging=Amber) */}
      {layers.zones &&
        parsedCells.zones.map((zone) => {
          const [x0, , z0] = gridToWorld(zone.minX - 0.48, zone.minY - 0.48, width, height, 0.024);
          const [x1, , z1] = gridToWorld(zone.maxX + 0.48, zone.maxY + 0.48, width, height, 0.024);
          const borderPts: [number, number, number][] = [
            [x0, 0.024, z0],
            [x1, 0.024, z0],
            [x1, 0.024, z1],
            [x0, 0.024, z1],
            [x0, 0.024, z0],
          ];
          return (
            <Line
              key={zone.id}
              points={borderPts}
              color={zone.color}
              lineWidth={2}
              transparent
              opacity={0.8}
            />
          );
        })}

      {/* Pickup floor stations */}
      <instancedMesh
        ref={pickupRef}
        args={[undefined, undefined, maxCells]}
        receiveShadow
        visible={layers.zones}
      >
        <boxGeometry args={[0.88, 0.028, 0.88]} />
        <meshStandardMaterial color="#BBF7D0" roughness={0.55} metalness={0.05} />
      </instancedMesh>

      {/* Drop-off floor stations (Frost & Slate teal accent pad) */}
      <instancedMesh
        ref={dropOffRef}
        args={[undefined, undefined, maxCells]}
        receiveShadow
        visible={layers.zones}
      >
        <boxGeometry args={[0.88, 0.028, 0.88]} />
        <meshStandardMaterial color="#bce0e4" roughness={0.55} metalness={0.05} />
      </instancedMesh>

      {/* Inductive charging floor pads + compact edge charging pedestals */}
      <instancedMesh
        ref={chargerPadRef}
        args={[undefined, undefined, maxCells]}
        receiveShadow
        visible={layers.zones}
      >
        <boxGeometry args={[0.86, 0.028, 0.86]} />
        <meshStandardMaterial color="#FDE68A" roughness={0.48} metalness={0.08} />
      </instancedMesh>

      {layers.zones &&
        parsedCells.chargers.map(([cx, cy], idx) => (
          <EquipmentModel
            key={`charger-unit-${idx}`}
            kind="charger"
            position={gridToWorld(cx, cy, width, height, 0)}
          />
        ))}

      {/* Non-obstructing facility conveyors & perimeter pallet props outside navigable floor */}
      {parsedCells.apronConveyors.map((conv) => (
        <EquipmentModel key={conv.id} kind="conveyor" position={conv.pos} rotationY={conv.rotY} />
      ))}
      {parsedCells.stagingCrates.map((crate) => (
        <EquipmentModel
          key={crate.id}
          kind="pallet_crate"
          position={crate.pos}
          rotationY={crate.rotY}
        />
      ))}

      {/* Dynamic temporary hazard obstacles (Base + warning bollard) */}
      <instancedMesh ref={obstacleBaseRef} args={[undefined, undefined, maxCells]} castShadow>
        <boxGeometry args={[0.76, 0.12, 0.76]} />
        <meshStandardMaterial color="#F59E0B" roughness={0.45} metalness={0.15} />
      </instancedMesh>
      <instancedMesh ref={obstaclePostRef} args={[undefined, undefined, maxCells]} castShadow>
        <cylinderGeometry args={[0.14, 0.22, 0.52, 16]} />
        <meshStandardMaterial color="#DC2626" roughness={0.4} metalness={0.12} />
      </instancedMesh>

      {/* Congestion traffic hotspot floor overlay */}
      <instancedMesh
        ref={congestionRef}
        args={[undefined, undefined, maxCells]}
        visible={layers.congestion}
      >
        <boxGeometry args={[0.92, 0.018, 0.92]} />
        <meshStandardMaterial color="#F59E0B" transparent opacity={0.42} roughness={0.5} />
      </instancedMesh>
    </group>
  );
}
