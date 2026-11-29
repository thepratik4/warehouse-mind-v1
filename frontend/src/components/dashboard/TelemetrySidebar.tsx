import { useMemo } from "react";
import type { SimulationState } from "../../types/simulation";
import { MetricsPanel } from "./MetricsPanel";
import { OrdersAndFleetPanel } from "./OrdersAndFleetPanel";
import { RobotInspector } from "./RobotInspector";

interface TelemetrySidebarProps {
  state: SimulationState | null;
  selectedRobotId: number | null;
  onSelectRobot: (robotId: number | null) => void;
  onToggleRobotAvailability: (robotId: number, available: boolean) => void;
}

export function TelemetrySidebar({
  state,
  selectedRobotId,
  onSelectRobot,
  onToggleRobotAvailability,
}: TelemetrySidebarProps) {
  const selectedRobot = useMemo(() => {
    if (!state || selectedRobotId === null) return null;
    return state.robots.find((r) => r.id === selectedRobotId) ?? null;
  }, [selectedRobotId, state]);

  const activeOrder = useMemo(() => {
    if (!state || !selectedRobot) return null;
    return (
      state.orders.find(
        (o) => o.assigned_robot === selectedRobot.id && o.status !== "Completed"
      ) ?? null
    );
  }, [selectedRobot, state]);

  return (
    <aside
      style={{
        width: "100%",
        height: "100%",
        display: "flex",
        flexDirection: "column",
        background: "var(--bg-panel)",
        borderLeft: "1px solid var(--border-subtle)",
        minHeight: 0,
      }}
    >
      {!state ? (
        <div style={{ padding: 20, color: "var(--text-muted)", fontSize: 13 }}>
          Connecting to WarehouseMind C++ simulation engine...
        </div>
      ) : (
        <>
          <MetricsPanel state={state} />
          <RobotInspector
            robot={selectedRobot}
            activeOrder={activeOrder}
            onToggleAvailability={onToggleRobotAvailability}
            onClearSelection={() => onSelectRobot(null)}
          />
          <OrdersAndFleetPanel
            robots={state.robots}
            orders={state.orders}
            selectedRobotId={selectedRobotId}
            onSelectRobot={(id) => onSelectRobot(id)}
          />
        </>
      )}
    </aside>
  );
}
