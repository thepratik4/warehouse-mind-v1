import { Line } from "@react-three/drei";
import { useMemo } from "react";
import type { RobotState } from "../../types/simulation";
import { gridToWorld } from "./WarehouseEnvironment";

interface RouteVisualizerProps {
  robot: RobotState;
  width: number;
  height: number;
  highlighted: boolean;
}

export function RouteVisualizer({
  robot,
  width,
  height,
  highlighted,
}: RouteVisualizerProps) {
  const points = useMemo(() => {
    if (!robot.route.length) return [];
    const pts: [number, number, number][] = [
      gridToWorld(robot.position.x, robot.position.y, width, height, highlighted ? 0.16 : 0.11),
    ];
    for (const wp of robot.route) {
      pts.push(gridToWorld(wp.x, wp.y, width, height, highlighted ? 0.16 : 0.11));
    }
    return pts;
  }, [height, highlighted, robot.position.x, robot.position.y, robot.route, width]);

  const goalPos = useMemo(() => {
    const dest = robot.destination ?? robot.route[robot.route.length - 1];
    if (!dest) return null;
    return gridToWorld(dest.x, dest.y, width, height, 0.08);
  }, [height, robot.destination, robot.route, width]);

  if (points.length < 2) {
    return null;
  }

  const color = highlighted ? "#22d3ee" : "#38bdf8";

  return (
    <group>
      <Line
        points={points}
        color={color}
        lineWidth={highlighted ? 3.0 : 1.5}
        transparent
        opacity={highlighted ? 0.95 : 0.36}
      />
      {goalPos && highlighted && (
        <mesh position={goalPos} rotation={[-Math.PI / 2, 0, 0]}>
          <ringGeometry args={[0.25, 0.38, 24]} />
          <meshBasicMaterial color="#22d3ee" transparent opacity={0.9} />
        </mesh>
      )}
    </group>
  );
}
