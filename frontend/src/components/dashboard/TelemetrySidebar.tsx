import { useMemo } from "react";
import type { SimulationState } from "../../types/simulation";
import { MetricsPanel } from "./MetricsPanel";
import { OrdersAndFleetPanel } from "./OrdersAndFleetPanel";
import { RobotInspector } from "./RobotInspector";

interface TelemetrySidebarProps {
  state: SimulationState | null;
  scenarios: string[];
  selectedRobotId: number | null;
  isBusy: boolean;
  onSelectRobot: (robotId: number | null) => void;
  onToggleRobotAvailability: (robotId: number, available: boolean) => void;
  onLoadScenario: (name: string) => void;
  onSpawnObstacles: (count: number) => void;
  onClearObstacles: () => void;
  onDisableAisle: (rowY: number) => void;
  onEnableAisle: (rowY: number) => void;
  onSetFleetSpeed: (speed: number) => void;
  onSetFleetSize: (count: number) => void;
  onSetArrivalRate: (rate: number) => void;
  onBlockCharger: () => void;
  onUnblockChargers: () => void;
  onSpawnEmergencyOrder: () => void;
}

export function TelemetrySidebar({
  state,
  scenarios,
  selectedRobotId,
  isBusy,
  onSelectRobot,
  onToggleRobotAvailability,
  onLoadScenario,
  onSpawnObstacles,
  onClearObstacles,
  onDisableAisle,
  onEnableAisle,
  onSetFleetSpeed,
  onSetFleetSize,
  onSetArrivalRate,
  onBlockCharger,
  onUnblockChargers,
  onSpawnEmergencyOrder,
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
        boxShadow: "-2px 0 10px rgba(24, 34, 48, 0.04)",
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
            state={state}
            scenarios={scenarios}
            selectedRobotId={selectedRobotId}
            isBusy={isBusy}
            onSelectRobot={(id) => onSelectRobot(id)}
            onLoadScenario={onLoadScenario}
            onSpawnObstacles={onSpawnObstacles}
            onClearObstacles={onClearObstacles}
            onDisableAisle={onDisableAisle}
            onEnableAisle={onEnableAisle}
            onSetFleetSpeed={onSetFleetSpeed}
            onSetFleetSize={onSetFleetSize}
            onSetArrivalRate={onSetArrivalRate}
            onBlockCharger={onBlockCharger}
            onUnblockChargers={onUnblockChargers}
            onSpawnEmergencyOrder={onSpawnEmergencyOrder}
          />
        </>
      )}
    </aside>
  );
}
