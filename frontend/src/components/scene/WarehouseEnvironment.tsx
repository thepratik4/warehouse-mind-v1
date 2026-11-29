import { Line } from "@react-three/drei";
import { useEffect, useMemo, useRef } from "react";
import * as THREE from "three";
import type { ThreeEvent } from "@react-three/fiber";
import type { WarehouseState } from "../../types/simulation";

interface WarehouseEnvironmentProps {
  warehouse: WarehouseState;
  showGrid: boolean;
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

function computeZoneBoxes(coords: [number, number][], idPrefix: string, label: string, color: string): ZoneBounds[] {
  if (coords.length === 0) return [];
  // Group nearby coordinates into local cluster zones (Manhattan distance <= 6)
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
        if (Math.abs(cx - nx) + Math.abs(cy - ny) <= 6) {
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

export function WarehouseEnvironment({
  warehouse,
  showGrid,
  interactionMode,
  onCellClick,
  onBackgroundClick,
}: WarehouseEnvironmentProps) {
  const { width, height, rows } = warehouse;
  const maxCells = Math.max(1, width * height);

  const parsedCells = useMemo(() => {
    const walls: [number, number][] = [];
    const shelves: [number, number][] = [];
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
        else if (ch === "S") {
          shelves.push([x, y]);
          rowHasShelf = true;
        } else if (ch === "P") pickups.push([x, y]);
        else if (ch === "D") dropOffs.push([x, y]);
        else if (ch === "C") chargers.push([x, y]);
        else if (ch === "X") obstacles.push([x, y]);
      }
      // Mark main horizontal transit aisles adjacent to shelf blocks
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

    const zones: ZoneBounds[] = [
      ...computeZoneBoxes(pickups, "pickup", "PICKUP", "#10b981"),
      ...computeZoneBoxes(dropOffs, "dropoff", "DROPOFF", "#22d3ee"),
      ...computeZoneBoxes(chargers, "charger", "CHARGING", "#f59e0b"),
    ];

    return { walls, shelves, pickups, dropOffs, chargers, obstacles, aisleStripes, zones };
  }, [height, rows, width]);

  const wallRef = useRef<THREE.InstancedMesh>(null);
  const shelfFrameRef = useRef<THREE.InstancedMesh>(null);
  const shelfTopBoxRef = useRef<THREE.InstancedMesh>(null);
  const shelfMidBoxRef = useRef<THREE.InstancedMesh>(null);
  const pickupRef = useRef<THREE.InstancedMesh>(null);
  const dropOffRef = useRef<THREE.InstancedMesh>(null);
  const chargerPadRef = useRef<THREE.InstancedMesh>(null);
  const chargerPylonRef = useRef<THREE.InstancedMesh>(null);
  const obstacleRef = useRef<THREE.InstancedMesh>(null);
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

    applyInstances(wallRef.current, parsedCells.walls, 0.65);
    applyInstances(shelfFrameRef.current, parsedCells.shelves, 0.9);
    applyInstances(shelfMidBoxRef.current, parsedCells.shelves, 0.55);
    applyInstances(shelfTopBoxRef.current, parsedCells.shelves, 1.32);
    applyInstances(pickupRef.current, parsedCells.pickups, 0.025);
    applyInstances(dropOffRef.current, parsedCells.dropOffs, 0.025);
    applyInstances(chargerPadRef.current, parsedCells.chargers, 0.025);
    applyInstances(chargerPylonRef.current, parsedCells.chargers, 0.28);
    applyInstances(obstacleRef.current, parsedCells.obstacles, 0.25);
    applyInstances(aisleRef.current, parsedCells.aisleStripes, 0.009);

    const congestedCoords: [number, number][] = (warehouse.congested_cells ?? []).map((c) => [
      c.position.x,
      c.position.y,
    ]);
    applyInstances(congestionRef.current, congestedCoords, 0.02);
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
      {/* Main industrial warehouse concrete slab */}
      <mesh
        rotation={[-Math.PI / 2, 0, 0]}
        position={[0, 0, 0]}
        receiveShadow
        onClick={handleFloorClick}
      >
        <planeGeometry args={[width + 2, height + 2]} />
        <meshStandardMaterial color="#0e141d" roughness={0.9} metalness={0.12} />
      </mesh>

      {/* Subtle inner operational deck plate */}
      <mesh rotation={[-Math.PI / 2, 0, 0]} position={[0, 0.005, 0]} receiveShadow>
        <planeGeometry args={[width, height]} />
        <meshStandardMaterial color="#121a26" roughness={0.85} metalness={0.15} />
      </mesh>

      {/* Painted transit aisle lane markings */}
      <instancedMesh
        ref={aisleRef}
        args={[undefined, undefined, maxCells]}
        receiveShadow
      >
        <boxGeometry args={[0.92, 0.004, 0.28]} />
        <meshStandardMaterial color="#1c2738" roughness={0.8} metalness={0.1} />
      </instancedMesh>

      {/* Zone perimeter outlines */}
      {parsedCells.zones.map((zone) => {
        const [x0, , z0] = gridToWorld(zone.minX - 0.48, zone.minY - 0.48, width, height, 0.03);
        const [x1, , z1] = gridToWorld(zone.maxX + 0.48, zone.maxY + 0.48, width, height, 0.03);
        const borderPts: [number, number, number][] = [
          [x0, 0.03, z0],
          [x1, 0.03, z0],
          [x1, 0.03, z1],
          [x0, 0.03, z1],
          [x0, 0.03, z0],
        ];
        return (
          <Line
            key={zone.id}
            points={borderPts}
            color={zone.color}
            lineWidth={1.5}
            transparent
            opacity={0.65}
          />
        );
      })}

      {/* Toggleable cell grid */}
      {showGrid && (
        <gridHelper
          args={[gridSize, gridSize, "#2a3b52", "#1b2636"]}
          position={[0, 0.015, 0]}
        />
      )}

      {/* Perimeter & interior structural walls */}
      <instancedMesh
        ref={wallRef}
        args={[undefined, undefined, maxCells]}
        castShadow
        receiveShadow
      >
        <boxGeometry args={[0.96, 1.3, 0.96]} />
        <meshStandardMaterial color="#273244" roughness={0.7} metalness={0.35} />
      </instancedMesh>

      {/* Industrial storage racks & pallet cargo */}
      <instancedMesh
        ref={shelfFrameRef}
        args={[undefined, undefined, maxCells]}
        castShadow
        receiveShadow
      >
        <boxGeometry args={[0.88, 1.8, 0.88]} />
        <meshStandardMaterial color="#1e293b" roughness={0.6} metalness={0.5} />
      </instancedMesh>
      <instancedMesh
        ref={shelfMidBoxRef}
        args={[undefined, undefined, maxCells]}
        castShadow
      >
        <boxGeometry args={[0.92, 0.14, 0.92]} />
        <meshStandardMaterial color="#b45309" roughness={0.5} metalness={0.45} />
      </instancedMesh>
      <instancedMesh
        ref={shelfTopBoxRef}
        args={[undefined, undefined, maxCells]}
        castShadow
      >
        <boxGeometry args={[0.72, 0.42, 0.72]} />
        <meshStandardMaterial color="#475569" roughness={0.65} metalness={0.2} />
      </instancedMesh>

      {/* Pickup stations (Emerald loading zone) */}
      <instancedMesh
        ref={pickupRef}
        args={[undefined, undefined, maxCells]}
        receiveShadow
      >
        <boxGeometry args={[0.88, 0.04, 0.88]} />
        <meshStandardMaterial
          color="#065f46"
          emissive="#10b981"
          emissiveIntensity={0.45}
          roughness={0.4}
        />
      </instancedMesh>

      {/* Drop-off stations (Cyan dispatch zone) */}
      <instancedMesh
        ref={dropOffRef}
        args={[undefined, undefined, maxCells]}
        receiveShadow
      >
        <boxGeometry args={[0.88, 0.04, 0.88]} />
        <meshStandardMaterial
          color="#0c4a6e"
          emissive="#22d3ee"
          emissiveIntensity={0.45}
          roughness={0.4}
        />
      </instancedMesh>

      {/* Charging stations (Amber inductive pad + pylon) */}
      <instancedMesh
        ref={chargerPadRef}
        args={[undefined, undefined, maxCells]}
        receiveShadow
      >
        <boxGeometry args={[0.86, 0.04, 0.86]} />
        <meshStandardMaterial
          color="#78350f"
          emissive="#f59e0b"
          emissiveIntensity={0.55}
          roughness={0.35}
        />
      </instancedMesh>
      <instancedMesh
        ref={chargerPylonRef}
        args={[undefined, undefined, maxCells]}
        castShadow
      >
        <cylinderGeometry args={[0.09, 0.12, 0.52, 12]} />
        <meshStandardMaterial
          color="#f59e0b"
          emissive="#d97706"
          emissiveIntensity={0.35}
          metalness={0.6}
          roughness={0.3}
        />
      </instancedMesh>

      {/* Temporary dynamic obstacles (Hazard barriers) */}
      <instancedMesh
        ref={obstacleRef}
        args={[undefined, undefined, maxCells]}
        castShadow
      >
        <boxGeometry args={[0.74, 0.5, 0.74]} />
        <meshStandardMaterial
          color="#991b1b"
          emissive="#ef4444"
          emissiveIntensity={0.35}
          roughness={0.5}
        />
      </instancedMesh>

      {/* Live cell traffic congestion hotspots */}
      <instancedMesh
        ref={congestionRef}
        args={[undefined, undefined, maxCells]}
      >
        <boxGeometry args={[0.92, 0.02, 0.92]} />
        <meshStandardMaterial
          color="#f59e0b"
          emissive="#ef4444"
          emissiveIntensity={0.7}
          transparent
          opacity={0.48}
        />
      </instancedMesh>
    </group>
  );
}
