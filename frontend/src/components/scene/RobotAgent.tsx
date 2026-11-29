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

const idTextureCache = new Map<number, THREE.CanvasTexture>();

function getRobotIdTexture(id: number): THREE.CanvasTexture {
  const cached = idTextureCache.get(id);
  if (cached) return cached;

  const canvas = document.createElement("canvas");
  canvas.width = 128;
  canvas.height = 64;
  const ctx = canvas.getContext("2d");
  if (ctx) {
    ctx.fillStyle = "rgba(10, 14, 20, 0.86)";
    ctx.beginPath();
    ctx.roundRect(8, 8, 112, 48, 10);
    ctx.fill();
    ctx.strokeStyle = "rgba(148, 163, 184, 0.45)";
    ctx.lineWidth = 3;
    ctx.stroke();

    ctx.fillStyle = "#e2e8f0";
    ctx.font = "bold 26px Consolas, monospace";
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.fillText(`R${id}`, 64, 34);
  }
  const texture = new THREE.CanvasTexture(canvas);
  texture.needsUpdate = true;
  idTextureCache.set(id, texture);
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
  const idTexture = useMemo(() => getRobotIdTexture(robot.id), [robot.id]);
  const carryingCargo = activeOrder?.status === "Delivering";

  const handleClick = (event: ThreeEvent<MouseEvent>) => {
    event.stopPropagation();
    onSelect(robot.id);
  };

  return (
    <group ref={groupRef} position={initialWorld} onClick={handleClick}>
      {/* Selection floor ring */}
      {selected && (
        <mesh rotation={[-Math.PI / 2, 0, 0]} position={[0, 0.04, 0]}>
          <ringGeometry args={[0.48, 0.6, 32]} />
          <meshBasicMaterial color="#22d3ee" />
        </mesh>
      )}

      {/* Rotating AMR chassis aligned to real travel heading */}
      <group ref={bodyRef}>
        {/* Main low-profile AMR chassis */}
        <mesh position={[0, 0.16, 0]} castShadow receiveShadow>
          <boxGeometry args={[0.68, 0.2, 0.78]} />
          <meshStandardMaterial
            color={selected ? "#283548" : "#1b2432"}
            roughness={0.45}
            metalness={0.6}
          />
        </mesh>

        {/* Status LED band */}
        <mesh position={[0, 0.27, 0]}>
          <boxGeometry args={[0.7, 0.04, 0.8]} />
          <meshStandardMaterial
            color={statusColor}
            emissive={statusColor}
            emissiveIntensity={robot.status === "Charging" ? 1.1 : 0.75}
            roughness={0.3}
          />
        </mesh>

        {/* Forward directional indicator bar (+Z front) */}
        <mesh position={[0, 0.2, 0.39]}>
          <boxGeometry args={[0.42, 0.08, 0.05]} />
          <meshStandardMaterial
            color="#f8fafc"
            emissive="#38bdf8"
            emissiveIntensity={0.85}
          />
        </mesh>

        {/* Directional nose wedge */}
        <mesh position={[0, 0.31, 0.24]} rotation={[Math.PI / 2, 0, 0]}>
          <coneGeometry args={[0.11, 0.2, 3]} />
          <meshStandardMaterial color={statusColor} emissive={statusColor} emissiveIntensity={0.6} />
        </mesh>

        {/* Payload tote when actively delivering an order */}
        {carryingCargo && (
          <mesh position={[0, 0.42, -0.04]} castShadow>
            <boxGeometry args={[0.46, 0.26, 0.48]} />
            <meshStandardMaterial
              color="#0284c7"
              emissive="#0369a1"
              emissiveIntensity={0.25}
              roughness={0.4}
            />
          </mesh>
        )}
      </group>

      {/* Lightweight WebGL sprite badge for unique robot ID */}
      <sprite position={[0, carryingCargo ? 0.82 : 0.64, 0]} scale={[0.72, 0.36, 1]}>
        <spriteMaterial map={idTexture} transparent depthTest={false} />
      </sprite>

      {/* Rich floating inspection callout only for the selected robot */}
      {selected && (
        <Html position={[0, carryingCargo ? 1.18 : 1.0, 0]} center distanceFactor={18}>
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
