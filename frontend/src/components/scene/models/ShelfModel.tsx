import { useMemo } from "react";
import * as THREE from "three";
import { WarehouseAsset } from "./WarehouseAsset";

export const SHELF_MODEL_URL = "/models/warehouse/pallet-racking-bay.glb";

export interface ShelfBayProps {
  /** World center [x, y, z] for this rack bay (may span 1-3 contiguous `'S'` cells). */
  position: [number, number, number];
  /** Number of grid cells this bay spans horizontally along its local X width. */
  cellSpan: number;
  /** Y rotation in radians (`0` for X-aligned aisles, `Math.PI / 2` for Z-aligned aisles). */
  rotationY?: number;
}

const POST_GEO = new THREE.BoxGeometry(0.06, 1.95, 0.06);
const BEAM_GEO = new THREE.BoxGeometry(0.92, 0.06, 0.78);
const CRATE_LARGE_GEO = new THREE.BoxGeometry(0.36, 0.34, 0.54);
const CRATE_SMALL_GEO = new THREE.BoxGeometry(0.34, 0.26, 0.48);

function ProceduralShelfFallback({ span }: { span: number }) {
  const totalWidth = Math.max(0.84, span * 0.94);
  const halfW = totalWidth / 2 - 0.05;

  return (
    <group>
      {/* 4 Steel upright beams */}
      {[
        [-halfW, 0.975, -0.34],
        [halfW, 0.975, -0.34],
        [-halfW, 0.975, 0.34],
        [halfW, 0.975, 0.34],
      ].map(([x, y, z], idx) => (
        <mesh key={idx} geometry={POST_GEO} position={[x, y, z]} castShadow receiveShadow>
          <meshStandardMaterial color="#1d4ed8" roughness={0.45} metalness={0.55} />
        </mesh>
      ))}

      {/* Lower & upper industrial orange load beams + pallets */}
      {[0.65, 1.38].map((levelY, idx) => (
        <group key={idx} position={[0, levelY, 0]}>
          <mesh geometry={BEAM_GEO} scale={[span, 1, 1]} castShadow receiveShadow>
            <meshStandardMaterial color="#ea580c" roughness={0.48} metalness={0.45} />
          </mesh>
          <mesh
            geometry={CRATE_LARGE_GEO}
            position={[-totalWidth * 0.2, 0.2, 0]}
            castShadow
            receiveShadow
          >
            <meshStandardMaterial color="#d6a874" roughness={0.85} metalness={0.05} />
          </mesh>
          <mesh
            geometry={CRATE_SMALL_GEO}
            position={[totalWidth * 0.2, 0.16, 0]}
            castShadow
            receiveShadow
          >
            <meshStandardMaterial color="#cbd5e1" roughness={0.6} metalness={0.15} />
          </mesh>
        </group>
      ))}
    </group>
  );
}

/**
 * Industrial Pallet Racking Bay powered by `/models/warehouse/pallet-racking-bay.glb`
 * with automatic footprint fitting across 1-3 adjacent shelf cells so racks align
 * crisply with aisles and never encroach on robot navigation lanes.
 */
export function ShelfModel({ position, cellSpan, rotationY = 0 }: ShelfBayProps) {
  const fitSize = useMemo<[number, number, number]>(
    () => [Math.max(0.86, cellSpan * 0.95), 2.15, 0.86],
    [cellSpan]
  );

  const rotationOffset = useMemo<[number, number, number]>(
    () => [0, rotationY, 0],
    [rotationY]
  );

  // Measure target footprint in pre-rotation bay coordinates, then rotate outer group
  return (
    <group position={position} rotation={rotationOffset}>
      <WarehouseAsset
        url={SHELF_MODEL_URL}
        fitSize={fitSize}
        preserveAspect={cellSpan >= 2}
        groundAlign
        castShadow
        receiveShadow
        fallback={<ProceduralShelfFallback span={cellSpan} />}
      />
    </group>
  );
}
