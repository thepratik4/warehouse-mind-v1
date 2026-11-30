import { useMemo } from "react";
import * as THREE from "three";
import { WarehouseAsset } from "./WarehouseAsset";

export type EquipmentKind = "conveyor" | "charger" | "pallet_crate";

const EQUIPMENT_MODEL_URLS: Record<EquipmentKind, string> = {
  conveyor: "/models/equipment/conveyor.glb",
  charger: "/models/equipment/charging_station.glb",
  pallet_crate: "/models/environment/pallet_crate.glb",
};

interface EquipmentModelProps {
  kind: EquipmentKind;
  position: [number, number, number];
  rotationY?: number;
  fitSize?: [number, number, number];
}

const CONVEYOR_FRAME_GEO = new THREE.BoxGeometry(1.75, 0.14, 0.56);
const CONVEYOR_BELT_GEO = new THREE.BoxGeometry(1.68, 0.04, 0.44);
const CONVEYOR_LEG_GEO = new THREE.BoxGeometry(0.07, 0.44, 0.07);
const CONVEYOR_BOX_GEO = new THREE.BoxGeometry(0.32, 0.24, 0.3);

const CHARGER_PEDESTAL_GEO = new THREE.BoxGeometry(0.28, 0.72, 0.2);
const CHARGER_CAP_GEO = new THREE.BoxGeometry(0.32, 0.08, 0.24);
const CHARGER_SCREEN_GEO = new THREE.BoxGeometry(0.18, 0.14, 0.02);

const PALLET_BASE_GEO = new THREE.BoxGeometry(0.74, 0.08, 0.74);
const PALLET_BOX_A_GEO = new THREE.BoxGeometry(0.34, 0.36, 0.34);
const PALLET_BOX_B_GEO = new THREE.BoxGeometry(0.3, 0.28, 0.58);

function ProceduralEquipmentFallback({ kind }: { kind: EquipmentKind }) {
  if (kind === "conveyor") {
    return (
      <group>
        {/* Steel support legs */}
        {[
          [-0.76, 0.22, -0.22],
          [0.76, 0.22, -0.22],
          [-0.76, 0.22, 0.22],
          [0.76, 0.22, 0.22],
        ].map(([x, y, z], idx) => (
          <mesh key={idx} geometry={CONVEYOR_LEG_GEO} position={[x, y, z]} castShadow receiveShadow>
            <meshStandardMaterial color="#475569" roughness={0.55} metalness={0.5} />
          </mesh>
        ))}
        {/* Conveyor side rails */}
        <mesh geometry={CONVEYOR_FRAME_GEO} position={[0, 0.47, 0]} castShadow receiveShadow>
          <meshStandardMaterial color="#334155" roughness={0.45} metalness={0.55} />
        </mesh>
        {/* Belt surface */}
        <mesh geometry={CONVEYOR_BELT_GEO} position={[0, 0.545, 0]} receiveShadow>
          <meshStandardMaterial color="#1e293b" roughness={0.8} metalness={0.15} />
        </mesh>
        {/* Outbound totes */}
        <mesh geometry={CONVEYOR_BOX_GEO} position={[-0.4, 0.68, 0]} castShadow>
          <meshStandardMaterial color="#2563eb" roughness={0.45} metalness={0.1} />
        </mesh>
        <mesh geometry={CONVEYOR_BOX_GEO} position={[0.35, 0.68, 0]} castShadow>
          <meshStandardMaterial color="#d6a874" roughness={0.85} metalness={0.05} />
        </mesh>
      </group>
    );
  }

  if (kind === "charger") {
    return (
      <group position={[0, 0, -0.28]}>
        <mesh geometry={CHARGER_PEDESTAL_GEO} position={[0, 0.36, 0]} castShadow receiveShadow>
          <meshStandardMaterial color="#f8fafc" roughness={0.35} metalness={0.25} />
        </mesh>
        <mesh geometry={CHARGER_CAP_GEO} position={[0, 0.74, 0]} castShadow>
          <meshStandardMaterial color="#f59e0b" roughness={0.3} metalness={0.35} />
        </mesh>
        <mesh geometry={CHARGER_SCREEN_GEO} position={[0, 0.52, 0.105]}>
          <meshStandardMaterial color="#fef3c7" emissive="#f59e0b" emissiveIntensity={0.65} />
        </mesh>
      </group>
    );
  }

  return (
    <group>
      <mesh geometry={PALLET_BASE_GEO} position={[0, 0.04, 0]} castShadow receiveShadow>
        <meshStandardMaterial color="#b4834e" roughness={0.9} metalness={0.05} />
      </mesh>
      <mesh geometry={PALLET_BOX_A_GEO} position={[-0.16, 0.26, -0.14]} castShadow receiveShadow>
        <meshStandardMaterial color="#d6a874" roughness={0.85} metalness={0.05} />
      </mesh>
      <mesh geometry={PALLET_BOX_B_GEO} position={[0.18, 0.22, 0.04]} castShadow receiveShadow>
        <meshStandardMaterial color="#cbd5e1" roughness={0.65} metalness={0.1} />
      </mesh>
    </group>
  );
}

/**
 * Loads non-rack warehouse equipment (`/models/equipment/*.glb` or `/models/environment/*.glb`)
 * with crisp industrial procedural fallback meshes when optional GLB assets are not yet supplied.
 */
export function EquipmentModel({
  kind,
  position,
  rotationY = 0,
  fitSize,
}: EquipmentModelProps) {
  const defaultFit = useMemo<[number, number, number]>(() => {
    if (fitSize) return fitSize;
    switch (kind) {
      case "conveyor":
        return [1.8, 0.9, 0.72];
      case "charger":
        return [0.42, 0.85, 0.42];
      case "pallet_crate":
        return [0.8, 0.65, 0.8];
    }
  }, [fitSize, kind]);

  const rotation = useMemo<[number, number, number]>(() => [0, rotationY, 0], [rotationY]);

  return (
    <group position={position} rotation={rotation}>
      <WarehouseAsset
        url={EQUIPMENT_MODEL_URLS[kind]}
        fitSize={defaultFit}
        preserveAspect
        groundAlign
        castShadow
        receiveShadow
        fallback={<ProceduralEquipmentFallback kind={kind} />}
      />
    </group>
  );
}
