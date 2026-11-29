import { useState } from "react";
import type { SimulationState } from "../../types/simulation";
import { AdvancedControlsPanel } from "./AdvancedControlsPanel";

interface OrdersAndFleetPanelProps {
  state: SimulationState;
  scenarios: string[];
  selectedRobotId: number | null;
  isBusy: boolean;
  onSelectRobot: (robotId: number) => void;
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

export function OrdersAndFleetPanel({
  state,
  scenarios,
  selectedRobotId,
  isBusy,
  onSelectRobot,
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
}: OrdersAndFleetPanelProps) {
  const [tab, setTab] = useState<"controls" | "orders" | "fleet" | "events">("controls");
  const { robots, orders, recent_events: recentEvents } = state;

  return (
    <section
      style={{
        display: "flex",
        flexDirection: "column",
        flex: 1,
        minHeight: 0,
        padding: "10px 14px",
      }}
    >
      <div style={{ display: "grid", gridTemplateColumns: "repeat(4, minmax(0, 1fr))", gap: "4px", marginBottom: "8px" }}>
        <TabButton active={tab === "controls"} label="Controls" onClick={() => setTab("controls")} />
        <TabButton
          active={tab === "orders"}
          label={`Orders (${orders.length})`}
          onClick={() => setTab("orders")}
        />
        <TabButton
          active={tab === "fleet"}
          label={`Fleet (${robots.length})`}
          onClick={() => setTab("fleet")}
        />
        <TabButton
          active={tab === "events"}
          label={`Logs (${recentEvents.length})`}
          onClick={() => setTab("events")}
        />
      </div>

      <div style={{ flex: 1, overflowY: "auto", display: "flex", flexDirection: "column", gap: "6px" }}>
        {tab === "controls" && (
          <AdvancedControlsPanel
            state={state}
            scenarios={scenarios}
            isBusy={isBusy}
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
        )}

        {tab === "orders" &&
          (orders.length === 0 ? (
            <EmptyHint text="No orders queued. Generate an order or raise arrival rate." />
          ) : (
            [...orders].reverse().map((order) => (
              <div
                key={order.id}
                onClick={() => {
                  if (order.assigned_robot !== null) {
                    onSelectRobot(order.assigned_robot);
                  }
                }}
                style={{
                  padding: "8px 9px",
                  borderRadius: "6px",
                  background: "var(--bg-elevated)",
                  border: "1px solid var(--border-subtle)",
                  fontSize: "11.5px",
                  cursor: order.assigned_robot !== null ? "pointer" : "default",
                }}
              >
                <div style={{ display: "flex", justifyContent: "space-between", marginBottom: 3 }}>
                  <span style={{ fontWeight: 600 }}>
                    Order #{order.id} ·{" "}
                    <span style={{ color: priorityColor(order.priority) }}>{order.priority}</span>
                  </span>
                  <span className="mono" style={{ color: orderStatusColor(order.status) }}>
                    {order.status}
                  </span>
                </div>
                <div
                  className="mono"
                  style={{
                    display: "flex",
                    justifyContent: "space-between",
                    color: "var(--text-muted)",
                    fontSize: "10.5px",
                  }}
                >
                  <span>
                    ({order.pickup_location.x},{order.pickup_location.y}) → (
                    {order.drop_off_location.x},{order.drop_off_location.y})
                  </span>
                  <span>
                    {order.assigned_robot !== null ? `AMR #${order.assigned_robot}` : "Unassigned"}
                  </span>
                </div>
              </div>
            ))
          ))}

        {tab === "fleet" &&
          (robots.length === 0 ? (
            <EmptyHint text="No robots spawned. Use Controls or Spawn Robot." />
          ) : (
            robots.map((robot) => {
              const isSelected = robot.id === selectedRobotId;
              return (
                <div
                  key={robot.id}
                  onClick={() => onSelectRobot(robot.id)}
                  style={{
                    padding: "8px 9px",
                    borderRadius: "6px",
                    background: isSelected ? "rgba(34, 211, 238, 0.1)" : "var(--bg-elevated)",
                    border: `1px solid ${
                      isSelected ? "rgba(34, 211, 238, 0.55)" : "var(--border-subtle)"
                    }`,
                    fontSize: "11.5px",
                    cursor: "pointer",
                  }}
                >
                  <div style={{ display: "flex", justifyContent: "space-between", marginBottom: 2 }}>
                    <span style={{ fontWeight: 600 }}>AMR #{robot.id}</span>
                    <span className="mono" style={{ color: "#67e8f9" }}>
                      {robot.status}
                    </span>
                  </div>
                  <div
                    className="mono"
                    style={{
                      display: "flex",
                      justifyContent: "space-between",
                      color: "var(--text-muted)",
                      fontSize: "10.5px",
                    }}
                  >
                    <span>
                      Pos ({robot.position.x},{robot.position.y})
                    </span>
                    <span>Bat {robot.battery_percentage.toFixed(0)}%</span>
                  </div>
                </div>
              );
            })
          ))}

        {tab === "events" &&
          (recentEvents.length === 0 ? (
            <EmptyHint text="Simulation event log is empty." />
          ) : (
            [...recentEvents].reverse().map((ev) => (
              <div
                key={ev.id}
                style={{
                  padding: "6px 8px",
                  borderRadius: "5px",
                  background: "var(--bg-elevated)",
                  border: "1px solid var(--border-subtle)",
                  fontSize: "11px",
                }}
              >
                <div
                  className="mono"
                  style={{ display: "flex", justifyContent: "space-between", color: "#94a3b8" }}
                >
                  <span style={{ color: eventColor(ev.type), fontWeight: 600 }}>{ev.type}</span>
                  <span>t={ev.timestep}</span>
                </div>
                <div style={{ color: "var(--text-primary)", marginTop: 2 }}>{ev.message}</div>
              </div>
            ))
          ))}
      </div>
    </section>
  );
}

function TabButton({
  active,
  label,
  onClick,
}: {
  active: boolean;
  label: string;
  onClick: () => void;
}) {
  return (
    <button
      type="button"
      onClick={onClick}
      style={{
        padding: "5px 4px",
        borderRadius: "5px",
        border: `1px solid ${active ? "rgba(34, 211, 238, 0.45)" : "var(--border-subtle)"}`,
        background: active ? "rgba(34, 211, 238, 0.12)" : "var(--bg-elevated)",
        color: active ? "#22d3ee" : "var(--text-secondary)",
        fontSize: "10.5px",
        fontWeight: 600,
        cursor: "pointer",
        whiteSpace: "nowrap",
        overflow: "hidden",
        textOverflow: "ellipsis",
      }}
    >
      {label}
    </button>
  );
}

function EmptyHint({ text }: { text: string }) {
  return (
    <div
      style={{
        padding: "14px",
        textAlign: "center",
        fontSize: "11.5px",
        color: "var(--text-muted)",
      }}
    >
      {text}
    </div>
  );
}

function priorityColor(priority: string): string {
  switch (priority) {
    case "Critical":
      return "#f87171";
    case "High":
      return "#fbbf24";
    case "Normal":
      return "#38bdf8";
    default:
      return "#94a3b8";
  }
}

function orderStatusColor(status: string): string {
  switch (status) {
    case "Completed":
      return "#34d399";
    case "Delivering":
      return "#22d3ee";
    case "Picking":
      return "#a78bfa";
    case "Assigned":
      return "#fbbf24";
    default:
      return "#94a3b8";
  }
}

function eventColor(type: string): string {
  if (type.includes("Blocked") || type.includes("Deadlock") || type.includes("Obstacle")) {
    return "#fbbf24";
  }
  if (type.includes("Congestion") || type.includes("Intersection")) {
    return "#f87171";
  }
  if (type.includes("Completed") || type.includes("Resolved")) {
    return "#34d399";
  }
  return "#38bdf8";
}
