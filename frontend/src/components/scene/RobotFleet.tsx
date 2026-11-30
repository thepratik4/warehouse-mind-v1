import { useMemo } from "react";
import type { OrderState, RobotState, WarehouseState } from "../../types/simulation";
import { RobotAgent } from "./RobotAgent";
import { RouteVisualizer } from "./RouteVisualizer";

interface RobotFleetProps {
  robots: RobotState[];
  orders: OrderState[];
  warehouse: WarehouseState;
  speedHz: number;
  lastStateUpdatedAtRef: React.MutableRefObject<number>;
  selectedRobotId: number | null;
  showAllPaths: boolean;
  showLabels: boolean;
  onSelectRobot: (robotId: number) => void;
}

export function RobotFleet({
  robots,
  orders,
  warehouse,
  speedHz,
  lastStateUpdatedAtRef,
  selectedRobotId,
  showAllPaths,
  showLabels,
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
        const activeOrder = activeOrderByRobot.get(robot.id);
        return (
          <group key={robot.id}>
            <RobotAgent
              robot={robot}
              activeOrder={activeOrder}
              width={warehouse.width}
              height={warehouse.height}
              speedHz={speedHz}
              showLabels={showLabels}
              lastStateUpdatedAtRef={lastStateUpdatedAtRef}
              selected={isSelected}
              onSelect={onSelectRobot}
            />
            {(isSelected || showAllPaths) && (
              <RouteVisualizer
                robot={robot}
                activeOrder={activeOrder}
                warehouse={warehouse}
                highlighted={isSelected}
              />
            )}
          </group>
        );
      })}
    </group>
  );
}
