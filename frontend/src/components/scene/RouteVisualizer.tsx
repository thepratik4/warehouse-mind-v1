import { Line } from "@react-three/drei";
import { useMemo } from "react";
import type { OrderState, RobotState, WarehouseState } from "../../types/simulation";
import { gridToWorld } from "./WarehouseEnvironment";

interface RouteVisualizerProps {
  robot: RobotState;
  activeOrder: OrderState | undefined;
  warehouse: WarehouseState;
  highlighted: boolean;
}

export function RouteVisualizer({
  robot,
  activeOrder,
  warehouse,
  highlighted,
}: RouteVisualizerProps) {
  const { width, height, rows } = warehouse;

  const isBlocked = robot.status === "Blocked" || robot.status === "OutOfBattery";

  const { activeSegment, plannedPoints, goalPos, goalColor } = useMemo(() => {
    const elevation = highlighted ? 0.12 : 0.08;
    const robotWorld = gridToWorld(robot.position.x, robot.position.y, width, height, elevation);

    // Filter out duplicate starting cell if route starts at robot position
    const remaining = robot.route.filter(
      (wp, idx) => idx > 0 || wp.x !== robot.position.x || wp.y !== robot.position.y
    );

    const activePts: [number, number, number][] = [];
    const plannedPts: [number, number, number][] = [];

    if (remaining.length > 0) {
      const nextWorld = gridToWorld(remaining[0].x, remaining[0].y, width, height, elevation + 0.01);
      activePts.push(robotWorld, nextWorld);

      plannedPts.push(robotWorld);
      for (const wp of remaining) {
        plannedPts.push(gridToWorld(wp.x, wp.y, width, height, elevation));
      }
    }

    const dest = robot.destination ?? remaining[remaining.length - 1] ?? null;
    const goal = dest ? gridToWorld(dest.x, dest.y, width, height, 0.045) : null;

    let destColor = "#2563EB";
    if (isBlocked) {
      destColor = "#DC2626";
    } else if (robot.status === "Charging") {
      destColor = "#F59E0B";
    } else if (dest) {
      const destChar = rows[dest.y]?.[dest.x] ?? ".";
      if (destChar === "P" || activeOrder?.status === "Picking") destColor = "#16A34A";
      else if (destChar === "D" || activeOrder?.status === "Delivering") destColor = "#2563EB";
      else if (destChar === "C") destColor = "#F59E0B";
    }

    return {
      activeSegment: activePts,
      plannedPoints: plannedPts,
      goalPos: goal,
      goalColor: destColor,
    };
  }, [
    activeOrder?.status,
    height,
    highlighted,
    isBlocked,
    robot.destination,
    robot.position.x,
    robot.position.y,
    robot.route,
    robot.status,
    rows,
    width,
  ]);

  if (plannedPoints.length < 2) {
    return null;
  }

  return (
    <group>
      {/* Planned full path: Blue dashed line (or Red if Blocked/Error) */}
      <Line
        points={plannedPoints}
        color={isBlocked ? "#DC2626" : "#2563EB"}
        lineWidth={highlighted ? 2.2 : 1.3}
        dashed
        dashSize={0.22}
        gapSize={0.14}
        transparent
        opacity={highlighted ? 0.9 : 0.4}
      />

      {/* Immediate active route segment: Green solid line (or Red if Blocked/Error) */}
      {activeSegment.length === 2 && (
        <Line
          points={activeSegment}
          color={isBlocked ? "#DC2626" : "#16A34A"}
          lineWidth={highlighted ? 3.6 : 2.1}
          transparent
          opacity={highlighted ? 0.96 : 0.55}
        />
      )}

      {/* Semantic Destination Target Marker (Pickup=Green, Dropoff=Blue, Charger=Amber, Error=Red) */}
      {goalPos && highlighted && (
        <group position={goalPos}>
          <mesh rotation={[-Math.PI / 2, 0, 0]}>
            <ringGeometry args={[0.24, 0.36, 28]} />
            <meshBasicMaterial color={goalColor} transparent opacity={0.92} />
          </mesh>
          <mesh position={[0, 0.24, 0]}>
            <coneGeometry args={[0.11, 0.24, 16]} />
            <meshStandardMaterial color={goalColor} roughness={0.35} />
          </mesh>
        </group>
      )}
    </group>
  );
}
