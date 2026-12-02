import { Html } from "@react-three/drei";
import { useFrame, type ThreeEvent } from "@react-three/fiber";
import { useEffect, useMemo, useRef } from "react";
import * as THREE from "three";
import type { OrderState, RobotState } from "../../types/simulation";
import { gridToWorld } from "./WarehouseEnvironment";
import { RobotModel } from "./models/RobotModel";

export type EffectiveRobotVisualStatus =
  | "Idle"
  | "Navigating"
  | "Picking"
  | "Delivering"
  | "Charging"
  | "Waiting"
  | "Error";

export function getEffectiveVisualStatus(
  robot: RobotState,
  activeOrder: OrderState | undefined
): EffectiveRobotVisualStatus {
  if (robot.status === "Blocked" || robot.status === "OutOfBattery") return "Error";
  if (robot.status === "Charging") return "Charging";
  if (robot.status === "Waiting") return "Waiting";
  if (robot.status === "Idle") return "Idle";
  if (activeOrder?.status === "Picking") return "Picking";
  if (activeOrder?.status === "Delivering") return "Delivering";
  return "Navigating";
}

export const VISUAL_STATUS_COLORS: Record<EffectiveRobotVisualStatus, string> = {
  Idle: "#5d6b72",
  Navigating: "#0d7480",
  Picking: "#0284c7",
  Delivering: "#15803d",
  Charging: "#b45309",
  Waiting: "#d97706",
  Error: "#b91c1c",
};

interface RobotAgentProps {
  robot: RobotState;
  activeOrder: OrderState | undefined;
  width: number;
  height: number;
  speedHz: number;
  showLabels: boolean;
  lastStateUpdatedAtRef: React.MutableRefObject<number>;
  selected: boolean;
  onSelect: (robotId: number) => void;
}

const SHARED_SELECT_RING_GEO = new THREE.RingGeometry(0.46, 0.55, 36);
const SHARED_HALO_DISC_GEO = new THREE.CircleGeometry(0.46, 32);

const badgeTextureCache = new Map<string, THREE.CanvasTexture>();

function getFrostSlateBadgeTexture(
  id: number,
  taskLabel: string,
  accent: string,
  selected: boolean
): THREE.CanvasTexture {
  const key = `${id}|${taskLabel}|${accent}|${selected ? 1 : 0}`;
  const cached = badgeTextureCache.get(key);
  if (cached) return cached;

  const canvas = document.createElement("canvas");
  canvas.width = 216;
  canvas.height = 76;
  const ctx = canvas.getContext("2d");
  if (ctx) {
    ctx.fillStyle = selected ? "#ecf0f2" : "rgba(255, 255, 255, 0.96)";
    ctx.beginPath();
    ctx.roundRect(6, 6, 204, 64, 8);
    ctx.fill();

    ctx.strokeStyle = selected ? "#0d7480" : "#cbd5db";
    ctx.lineWidth = selected ? 3 : 2;
    ctx.stroke();

    ctx.fillStyle = accent;
    ctx.beginPath();
    ctx.roundRect(14, 15, 6, 46, 2);
    ctx.fill();

    ctx.fillStyle = "#1f3038";
    ctx.font = "600 22px Geist, Inter, system-ui, sans-serif";
    ctx.textAlign = "left";
    ctx.textBaseline = "middle";
    ctx.fillText(`AMR-${id}`, 30, 27);

    ctx.fillStyle = accent;
    ctx.font = "500 15px Geist Mono, Consolas, monospace";
    ctx.fillText(taskLabel, 30, 51);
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
  showLabels,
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

    const currentYaw = bodyRef.current.rotation.y;
    let diff = headingRef.current - currentYaw;
    while (diff > Math.PI) diff -= Math.PI * 2;
    while (diff < -Math.PI) diff += Math.PI * 2;
    bodyRef.current.rotation.y += diff * Math.min(1, delta * 14);
  });

  const visualStatus = getEffectiveVisualStatus(robot, activeOrder);
  const statusColor = VISUAL_STATUS_COLORS[visualStatus];
  const carryingCargo = activeOrder?.status === "Delivering";
  const shortTask = activeOrder
    ? `#${activeOrder.id} ${activeOrder.status}`
    : visualStatus;

  const badgeTexture = useMemo(
    () => getFrostSlateBadgeTexture(robot.id, shortTask, statusColor, selected),
    [robot.id, shortTask, statusColor, selected]
  );

  const handleClick = (event: ThreeEvent<MouseEvent>) => {
    event.stopPropagation();
    onSelect(robot.id);
  };

  return (
    <group ref={groupRef} position={initialWorld} onClick={handleClick}>
      <mesh
        geometry={SHARED_HALO_DISC_GEO}
        rotation={[-Math.PI / 2, 0, 0]}
        position={[0, 0.022, 0]}
      >
        <meshBasicMaterial
          color={statusColor}
          transparent
          opacity={selected ? 0.2 : 0.08}
        />
      </mesh>

      {selected && (
        <mesh
          geometry={SHARED_SELECT_RING_GEO}
          rotation={[-Math.PI / 2, 0, 0]}
          position={[0, 0.03, 0]}
        >
          <meshBasicMaterial color="#0d7480" />
        </mesh>
      )}

      <group ref={bodyRef}>
        <RobotModel
          statusColor={statusColor}
          status={robot.status}
          selected={selected}
          carryingCargo={carryingCargo}
        />
      </group>

      {showLabels && (
        <sprite position={[0, carryingCargo ? 0.98 : 0.8, 0]} scale={[1.08, 0.38, 1]}>
          <spriteMaterial map={badgeTexture} transparent depthTest={false} />
        </sprite>
      )}

      {selected && (
        <Html position={[0, carryingCargo ? 1.42 : 1.24, 0]} center distanceFactor={20}>
          <div
            style={{
              background: "#ffffff",
              border: "1px solid #cbd5db",
              borderTop: `3px solid ${statusColor}`,
              borderRadius: "6px",
              padding: "7px 10px",
              fontSize: "11.5px",
              lineHeight: 1.4,
              color: "#1f3038",
              whiteSpace: "nowrap",
              pointerEvents: "none",
              boxShadow: "0 8px 20px rgba(31, 48, 56, 0.14)",
            }}
          >
            <div style={{ display: "flex", justifyContent: "space-between", gap: "12px", fontWeight: 500 }}>
              <span>AMR-{robot.id}</span>
              <span style={{ color: statusColor }}>{visualStatus}</span>
            </div>
            <div className="mono" style={{ color: "#5d6b72", fontSize: "11px" }}>
              ({robot.position.x}, {robot.position.y}) · {robot.battery_percentage.toFixed(1)}%
            </div>
            <div style={{ color: "#1f3038" }}>
              {activeOrder
                ? `Order #${activeOrder.id} · ${activeOrder.status}`
                : robot.destination
                  ? `Dest (${robot.destination.x}, ${robot.destination.y})`
                  : "Standby"}
            </div>
          </div>
        </Html>
      )}
    </group>
  );
}
