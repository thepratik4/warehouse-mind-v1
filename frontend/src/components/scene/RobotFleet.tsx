import { useMemo } from "react";
import type { OrderState, RobotState } from "../../types/simulation";
import { RobotAgent } from "./RobotAgent";
import { RouteVisualizer } from "./RouteVisualizer";

interface RobotFleetProps {
  robots: RobotState[];
  orders: OrderState[];
  width: number;
  height: number;
  speedHz: number;
  lastStateUpdatedAtRef: React.MutableRefObject<number>;
  selectedRobotId: number | null;
  showAllPaths: boolean;
  onSelectRobot: (robotId: number) => void;
}

export function RobotFleet({
  robots,
  orders,
  width,
  height,
  speedHz,
  lastStateUpdatedAtRef,
  selectedRobotId,
  showAllPaths,
  onSelectRobot,
}: RobotFleetProps) {
  const activeOrderByRobot = useMemo(() => {
    const map = new Map<number, OrderState>();
    for (const order of orders) {
      if (order.assigned_robot !== null && order.status !== "Completed") {
        map.set(order.assigned_robot, order);
      }
    }
    return map;
  }, [orders]);

  return (
    <group>
      {robots.map((robot) => {
        const isSelected = robot.id === selectedRobotId;
        return (
          <group key={robot.id}>
            <RobotAgent
              robot={robot}
              activeOrder={activeOrderByRobot.get(robot.id)}
              width={width}
              height={height}
              speedHz={speedHz}
              lastStateUpdatedAtRef={lastStateUpdatedAtRef}
              selected={isSelected}
              onSelect={onSelectRobot}
            />
            {(isSelected || showAllPaths) && (
              <RouteVisualizer
                robot={robot}
                width={width}
                height={height}
                highlighted={isSelected}
              />
            )}
          </group>
        );
      })}
    </group>
  );
}
