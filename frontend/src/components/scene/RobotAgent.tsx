import { Html } from "@react-three/drei";
import { useFrame, type ThreeEvent } from "@react-three/fiber";
import { useEffect, useMemo, useRef } from "react";
import * as THREE from "three";
import type { OrderState, RobotState, RobotStatus } from "../../types/simulation";
import { gridToWorld } from "./WarehouseEnvironment";

interface RobotAgentProps {
  robot: RobotState;
  activeOrder: OrderState | undefined;
  width: number;
  height: number;
  speedHz: number;
  lastStateUpdatedAtRef: React.MutableRefObject<number>;
  selected: boolean;
  onSelect: (robotId: number) => void;
}

const STATUS_COLORS: Record<RobotStatus, string> = {
  Idle: "#64748b",
  Moving: "#22d3ee",
  Waiting: "#f59e0b",
  Charging: "#10b981",
  Blocked: "#ef4444",
  OutOfBattery: "#dc2626",
};

// Shared geometries across all 20+ robot instances to minimize WebGL allocations
const SHARED_CHASSIS_GEO = new THREE.BoxGeometry(0.68, 0.2, 0.78);
const SHARED_LED_GEO = new THREE.BoxGeometry(0.7, 0.04, 0.8);
const SHARED_HEADLIGHT_GEO = new THREE.BoxGeometry(0.42, 0.08, 0.05);
const SHARED_NOSE_GEO = new THREE.ConeGeometry(0.11, 0.2, 3);
const SHARED_CARGO_GEO = new THREE.BoxGeometry(0.46, 0.26, 0.48);
const SHARED_SELECT_RING_GEO = new THREE.RingGeometry(0.48, 0.6, 32);

const badgeTextureCache = new Map<string, THREE.CanvasTexture>();

function getRobotBadgeTexture(id: number, taskLabel: string, accent: string): THREE.CanvasTexture {
  const key = `${id}|${taskLabel}|${accent}`;
  const cached = badgeTextureCache.get(key);
  if (cached) return cached;

  const canvas = document.createElement("canvas");
  canvas.width = 192;
  canvas.height = 72;
  const ctx = canvas.getContext("2d");
  if (ctx) {
    ctx.fillStyle = "rgba(10, 14, 20, 0.88)";
    ctx.beginPath();
    ctx.roundRect(6, 6, 180, 60, 10);
    ctx.fill();
    ctx.strokeStyle = accent;
    ctx.lineWidth = 3;
    ctx.stroke();

    ctx.fillStyle = "#f1f5f9";
    ctx.font = "bold 24px Consolas, monospace";
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.fillText(`R${id}`, 96, 24);

    ctx.fillStyle = accent;
    ctx.font = "bold 17px Consolas, monospace";
    ctx.fillText(taskLabel, 96, 49);
  }
  const texture = new THREE.CanvasTexture(canvas);
  texture.needsUpdate = true;
  if (badgeTextureCache.size > 400) {
    badgeTextureCache.clear();
  }
  badgeTextureCache.set(key, texture);
  return texture;
}

export function RobotAgent({
  robot,
  activeOrder,
  width,
  height,
  speedHz,
  lastStateUpdatedAtRef,
  selected,
  onSelect,
}: RobotAgentProps) {
  const groupRef = useRef<THREE.Group>(null);
  const bodyRef = useRef<THREE.Group>(null);

  const initialWorld = useMemo(
    () => new THREE.Vector3(...gridToWorld(robot.position.x, robot.position.y, width, height, 0)),
    // eslint-disable-next-line react-hooks/exhaustive-deps
    []
  );

  const prevWorldRef = useRef<THREE.Vector3>(initialWorld.clone());
  const targetWorldRef = useRef<THREE.Vector3>(initialWorld.clone());
  const transitionStartRef = useRef<number>(performance.now());
  const headingRef = useRef<number>(0);

  useEffect(() => {
    const [tx, ty, tz] = gridToWorld(robot.position.x, robot.position.y, width, height, 0);
    const nextTarget = new THREE.Vector3(tx, ty, tz);

    if (groupRef.current) {
      prevWorldRef.current.copy(groupRef.current.position);
    } else {
      prevWorldRef.current.copy(targetWorldRef.current);
    }

    targetWorldRef.current.copy(nextTarget);
    transitionStartRef.current = lastStateUpdatedAtRef.current;

    // Update target heading from actual backend step or next planned waypoint
    const dx = nextTarget.x - prevWorldRef.current.x;
    const dz = nextTarget.z - prevWorldRef.current.z;
    if (Math.hypot(dx, dz) > 0.05) {
      headingRef.current = Math.atan2(dx, dz);
    } else if (robot.route.length > 0) {
      const nextWp = robot.route.find(
        (wp) => wp.x !== robot.position.x || wp.y !== robot.position.y
      );
      if (nextWp) {
        const [wx, , wz] = gridToWorld(nextWp.x, nextWp.y, width, height, 0);
        const rdx = wx - nextTarget.x;
        const rdz = wz - nextTarget.z;
        if (Math.hypot(rdx, rdz) > 0.05) {
          headingRef.current = Math.atan2(rdx, rdz);
        }
      }
    }
  }, [
    height,
    lastStateUpdatedAtRef,
    robot.position.x,
    robot.position.y,
    robot.route,
    width,
  ]);

  useFrame((_, delta) => {
    if (!groupRef.current || !bodyRef.current) return;

    const stepMs = Math.max(40, (1000 / Math.max(0.2, speedHz)) * 0.92);
    const elapsed = performance.now() - transitionStartRef.current;
    const alpha = Math.min(1, Math.max(0, elapsed / stepMs));

    groupRef.current.position.lerpVectors(prevWorldRef.current, targetWorldRef.current, alpha);

    // Smooth shortest-angle heading alignment
    const currentYaw = bodyRef.current.rotation.y;
    let diff = headingRef.current - currentYaw;
    while (diff > Math.PI) diff -= Math.PI * 2;
    while (diff < -Math.PI) diff += Math.PI * 2;
    bodyRef.current.rotation.y += diff * Math.min(1, delta * 14);
  });

  const statusColor = STATUS_COLORS[robot.status] ?? "#64748b";
  const carryingCargo = activeOrder?.status === "Delivering";
  const shortTask = activeOrder
    ? `#${activeOrder.id} ${activeOrder.status.slice(0, 4).toUpperCase()}`
    : robot.status.toUpperCase();
  const badgeTexture = useMemo(
    () => getRobotBadgeTexture(robot.id, shortTask, statusColor),
    [robot.id, shortTask, statusColor]
  );

  const handleClick = (event: ThreeEvent<MouseEvent>) => {
    event.stopPropagation();
    onSelect(robot.id);
  };

  return (
    <group ref={groupRef} position={initialWorld} onClick={handleClick}>
      {/* Selection floor ring */}
      {selected && (
        <mesh
          geometry={SHARED_SELECT_RING_GEO}
          rotation={[-Math.PI / 2, 0, 0]}
          position={[0, 0.04, 0]}
        >
          <meshBasicMaterial color="#22d3ee" />
        </mesh>
      )}

      {/* Rotating AMR chassis aligned to real travel heading */}
      <group ref={bodyRef}>
        <mesh geometry={SHARED_CHASSIS_GEO} position={[0, 0.16, 0]} castShadow receiveShadow>
          <meshStandardMaterial
            color={selected ? "#283548" : "#1b2432"}
            roughness={0.45}
            metalness={0.6}
          />
        </mesh>

        {/* Status LED band */}
        <mesh geometry={SHARED_LED_GEO} position={[0, 0.27, 0]}>
          <meshStandardMaterial
            color={statusColor}
            emissive={statusColor}
            emissiveIntensity={robot.status === "Charging" ? 1.1 : 0.75}
            roughness={0.3}
          />
        </mesh>

        {/* Forward directional indicator bar (+Z front) */}
        <mesh geometry={SHARED_HEADLIGHT_GEO} position={[0, 0.2, 0.39]}>
          <meshStandardMaterial
            color="#f8fafc"
            emissive="#38bdf8"
            emissiveIntensity={0.85}
          />
        </mesh>

        {/* Directional nose wedge */}
        <mesh geometry={SHARED_NOSE_GEO} position={[0, 0.31, 0.24]} rotation={[Math.PI / 2, 0, 0]}>
          <meshStandardMaterial color={statusColor} emissive={statusColor} emissiveIntensity={0.6} />
        </mesh>

        {/* Payload tote when actively delivering an order */}
        {carryingCargo && (
          <mesh geometry={SHARED_CARGO_GEO} position={[0, 0.42, -0.04]} castShadow>
            <meshStandardMaterial
              color="#0284c7"
              emissive="#0369a1"
              emissiveIntensity={0.25}
              roughness={0.4}
            />
          </mesh>
        )}
      </group>

      {/* Lightweight WebGL sprite badge showing unique ID + current task */}
      <sprite position={[0, carryingCargo ? 0.86 : 0.68, 0]} scale={[1.05, 0.4, 1]}>
        <spriteMaterial map={badgeTexture} transparent depthTest={false} />
      </sprite>

      {/* Detailed inspection callout for the selected robot */}
      {selected && (
        <Html position={[0, carryingCargo ? 1.24 : 1.06, 0]} center distanceFactor={18}>
          <div
            style={{
              background: "rgba(10, 14, 20, 0.92)",
              border: "1px solid rgba(34, 211, 238, 0.65)",
              borderRadius: "6px",
              padding: "6px 9px",
              fontSize: "11px",
              lineHeight: 1.35,
              color: "#e6edf7",
              whiteSpace: "nowrap",
              pointerEvents: "none",
              boxShadow: "0 8px 24px rgba(0, 0, 0, 0.55)",
            }}
          >
            <div style={{ fontWeight: 700, color: "#22d3ee" }}>
              AMR #{robot.id} · {robot.status}
            </div>
            <div className="mono" style={{ color: "#94a3b8" }}>
              Pos ({robot.position.x}, {robot.position.y}) · Bat{" "}
              {robot.battery_percentage.toFixed(1)}%
            </div>
            <div style={{ color: "#cbd5e1" }}>
              {activeOrder
                ? `Order #${activeOrder.id} (${activeOrder.status})`
                : robot.destination
                  ? `Dest (${robot.destination.x}, ${robot.destination.y})`
                  : "No active task"}
            </div>
          </div>
        </Html>
      )}
    </group>
  );
}
