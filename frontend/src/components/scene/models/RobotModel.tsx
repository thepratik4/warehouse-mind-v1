import { useMemo } from "react";
import * as THREE from "three";
import type { RobotStatus } from "../../../types/simulation";
import { WarehouseAsset } from "./WarehouseAsset";

export const AMR_MODEL_URL = "/models/robots/robot_model.glb";

interface RobotModelProps {
  statusColor: string;
  status: RobotStatus;
  selected: boolean;
  carryingCargo: boolean;
}

// Shared fallback geometries across all 20+ AMRs to keep draw allocations minimal
const FALLBACK_DECK_GEO = new THREE.BoxGeometry(0.64, 0.14, 0.78);
const FALLBACK_UPPER_COWL_GEO = new THREE.BoxGeometry(0.54, 0.08, 0.62);
const FALLBACK_BUMPER_GEO = new THREE.BoxGeometry(0.66, 0.05, 0.8);
const FALLBACK_WHEEL_GEO = new THREE.CylinderGeometry(0.08, 0.08, 0.055, 16);
const FALLBACK_LIDAR_BASE_GEO = new THREE.CylinderGeometry(0.085, 0.1, 0.06, 18);
const FALLBACK_LIDAR_OPTIC_GEO = new THREE.CylinderGeometry(0.065, 0.065, 0.04, 18);
const SHARED_CARGO_TOTE_GEO = new THREE.BoxGeometry(0.42, 0.24, 0.44);
const SHARED_CARGO_LID_GEO = new THREE.BoxGeometry(0.44, 0.04, 0.46);
const SHARED_STATUS_BEACON_GEO = new THREE.CylinderGeometry(0.055, 0.065, 0.05, 16);
const SHARED_DIRECTION_LIGHT_GEO = new THREE.BoxGeometry(0.32, 0.035, 0.04);

function ProceduralAmrFallback({ statusColor, status }: { statusColor: string; status: RobotStatus }) {
  const bodyColor = "#f8fafc";
  const trimColor = "#334155";
  const wheelMatProps = { color: "#1e293b", roughness: 0.75, metalness: 0.2 };

  return (
    <group>
      {/* 4 Industrial drive & caster wheels resting at y = 0 */}
      {[
        [-0.29, 0.08, 0.25],
        [0.29, 0.08, 0.25],
        [-0.29, 0.08, -0.25],
        [0.29, 0.08, -0.25],
      ].map(([x, y, z], idx) => (
        <mesh
          key={idx}
          geometry={FALLBACK_WHEEL_GEO}
          position={[x, y, z]}
          rotation={[0, 0, Math.PI / 2]}
          castShadow
        >
          <meshStandardMaterial {...wheelMatProps} />
        </mesh>
      ))}

      {/* Lower protective chassis skirt */}
      <mesh geometry={FALLBACK_BUMPER_GEO} position={[0, 0.11, 0]} castShadow receiveShadow>
        <meshStandardMaterial color={trimColor} roughness={0.55} metalness={0.35} />
      </mesh>

      {/* Main industrial white/silver AMR shell */}
      <mesh geometry={FALLBACK_DECK_GEO} position={[0, 0.18, 0]} castShadow receiveShadow>
        <meshStandardMaterial color={bodyColor} roughness={0.38} metalness={0.18} />
      </mesh>

      {/* Upper payload lift deck */}
      <mesh geometry={FALLBACK_UPPER_COWL_GEO} position={[0, 0.27, -0.02]} castShadow receiveShadow>
        <meshStandardMaterial color="#e2e8f0" roughness={0.42} metalness={0.25} />
      </mesh>

      {/* Forward +Z LiDAR dome */}
      <mesh geometry={FALLBACK_LIDAR_BASE_GEO} position={[0, 0.31, 0.24]} castShadow>
        <meshStandardMaterial color="#1e293b" roughness={0.4} metalness={0.5} />
      </mesh>
      <mesh geometry={FALLBACK_LIDAR_OPTIC_GEO} position={[0, 0.355, 0.24]}>
        <meshStandardMaterial
          color={statusColor}
          emissive={statusColor}
          emissiveIntensity={status === "Moving" ? 0.65 : 0.4}
          roughness={0.2}
        />
      </mesh>

      {/* Front LED direction bar */}
      <mesh geometry={SHARED_DIRECTION_LIGHT_GEO} position={[0, 0.17, 0.395]}>
        <meshStandardMaterial color="#ffffff" emissive="#2563eb" emissiveIntensity={0.65} />
      </mesh>
    </group>
  );
}

/**
 * Renders the warehouse Autonomous Mobile Robot (AMR) using the local GLB asset
 * (`/models/robots/robot_model.glb`) with bounding-box grounding (`y = 0`), a smooth
 * procedural fallback while loading or unavailable, status indicators, and active payload tote.
 */
export function RobotModel({
  statusColor,
  status,
  selected,
  carryingCargo,
}: RobotModelProps) {
  const fitSize = useMemo<[number, number, number]>(() => [0.72, 0.62, 0.84], []);

  return (
    <group>
      <WarehouseAsset
        url={AMR_MODEL_URL}
        fitSize={fitSize}
        preserveAspect
        groundAlign
        castShadow
        receiveShadow
        fallback={<ProceduralAmrFallback statusColor={statusColor} status={status} />}
      />

      {/* Forward directional indicator bar (+Z front) */}
      <mesh geometry={SHARED_DIRECTION_LIGHT_GEO} position={[0, 0.16, 0.42]}>
        <meshStandardMaterial
          color="#f8fafc"
          emissive={selected ? "#2563EB" : "#38bdf8"}
          emissiveIntensity={0.8}
        />
      </mesh>

      {/* Roof status beacon (Clear visual encoding for Idle/Moving/Charging/Waiting/Blocked) */}
      <mesh geometry={SHARED_STATUS_BEACON_GEO} position={[0, carryingCargo ? 0.69 : 0.44, 0.24]}>
        <meshStandardMaterial
          color={statusColor}
          emissive={statusColor}
          emissiveIntensity={status === "Charging" || status === "Blocked" ? 0.9 : 0.55}
          roughness={0.25}
        />
      </mesh>

      {/* Industrial shipping tote mounted when delivering an active order */}
      {carryingCargo && (
        <group position={[0, 0.52, -0.04]}>
          <mesh geometry={SHARED_CARGO_TOTE_GEO} castShadow receiveShadow>
            <meshStandardMaterial color="#2563eb" roughness={0.42} metalness={0.12} />
          </mesh>
          <mesh geometry={SHARED_CARGO_LID_GEO} position={[0, 0.13, 0]} castShadow>
            <meshStandardMaterial color="#1e40af" roughness={0.5} metalness={0.15} />
          </mesh>
        </group>
      )}
    </group>
  );
}
