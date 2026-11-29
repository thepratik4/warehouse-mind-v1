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

export function WarehouseEnvironment({
  warehouse,
  showGrid,
  interactionMode,
  onCellClick,
  onBackgroundClick,
}: WarehouseEnvironmentProps) {
  const { width, height, rows } = warehouse;

  const parsedCells = useMemo(() => {
    const walls: [number, number][] = [];
    const shelves: [number, number][] = [];
    const pickups: [number, number][] = [];
    const dropOffs: [number, number][] = [];
    const chargers: [number, number][] = [];
    const obstacles: [number, number][] = [];

    for (let y = 0; y < height; y += 1) {
      const row = rows[y] ?? "";
      for (let x = 0; x < width; x += 1) {
        const ch = row[x] ?? ".";
        if (ch === "#") walls.push([x, y]);
        else if (ch === "S") shelves.push([x, y]);
        else if (ch === "P") pickups.push([x, y]);
        else if (ch === "D") dropOffs.push([x, y]);
        else if (ch === "C") chargers.push([x, y]);
        else if (ch === "X") obstacles.push([x, y]);
      }
    }

    return { walls, shelves, pickups, dropOffs, chargers, obstacles };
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

  useEffect(() => {
    const dummy = new THREE.Object3D();

    const applyInstances = (
      mesh: THREE.InstancedMesh | null,
      coords: [number, number][],
      elevation: number,
      scaleY = 1
    ) => {
      if (!mesh) return;
      coords.forEach(([x, y], index) => {
        const [wx, wy, wz] = gridToWorld(x, y, width, height, elevation);
        dummy.position.set(wx, wy, wz);
        dummy.scale.set(1, scaleY, 1);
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
  }, [height, parsedCells, width]);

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
    <group>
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
        args={[undefined, undefined, Math.max(1, parsedCells.walls.length)]}
        castShadow
        receiveShadow
      >
        <boxGeometry args={[0.96, 1.3, 0.96]} />
        <meshStandardMaterial color="#273244" roughness={0.7} metalness={0.35} />
      </instancedMesh>

      {/* Industrial storage racks & pallet cargo */}
      <instancedMesh
        ref={shelfFrameRef}
        args={[undefined, undefined, Math.max(1, parsedCells.shelves.length)]}
        castShadow
        receiveShadow
      >
        <boxGeometry args={[0.88, 1.8, 0.88]} />
        <meshStandardMaterial
          color="#1e293b"
          roughness={0.6}
          metalness={0.5}
          wireframe={false}
        />
      </instancedMesh>
      <instancedMesh
        ref={shelfMidBoxRef}
        args={[undefined, undefined, Math.max(1, parsedCells.shelves.length)]}
        castShadow
      >
        <boxGeometry args={[0.92, 0.14, 0.92]} />
        <meshStandardMaterial color="#b45309" roughness={0.5} metalness={0.45} />
      </instancedMesh>
      <instancedMesh
        ref={shelfTopBoxRef}
        args={[undefined, undefined, Math.max(1, parsedCells.shelves.length)]}
        castShadow
      >
        <boxGeometry args={[0.72, 0.42, 0.72]} />
        <meshStandardMaterial color="#475569" roughness={0.65} metalness={0.2} />
      </instancedMesh>

      {/* Pickup stations (Emerald loading zone) */}
      <instancedMesh
        ref={pickupRef}
        args={[undefined, undefined, Math.max(1, parsedCells.pickups.length)]}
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
        args={[undefined, undefined, Math.max(1, parsedCells.dropOffs.length)]}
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
        args={[undefined, undefined, Math.max(1, parsedCells.chargers.length)]}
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
        args={[undefined, undefined, Math.max(1, parsedCells.chargers.length)]}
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
        args={[undefined, undefined, Math.max(1, parsedCells.obstacles.length)]}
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
    </group>
  );
}
