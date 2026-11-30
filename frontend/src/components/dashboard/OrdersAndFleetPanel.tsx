import { useState } from "react";
import type { SimulationState } from "../../types/simulation";
import { VISUAL_STATUS_COLORS, getEffectiveVisualStatus } from "../scene/RobotAgent";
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
      <div
        style={{
          display: "grid",
          gridTemplateColumns: "repeat(4, minmax(0, 1fr))",
          gap: "4px",
          padding: "3px",
          borderRadius: "8px",
          background: "var(--bg-elevated)",
          border: "1px solid var(--border-subtle)",
          marginBottom: "9px",
        }}
      >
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
          label={`Event Logs (${recentEvents.length})`}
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
                  padding: "8px 10px",
                  borderRadius: "7px",
                  background: "var(--bg-subtle)",
                  border: "1px solid var(--border-subtle)",
                  fontSize: "11.5px",
                  cursor: order.assigned_robot !== null ? "pointer" : "default",
                }}
              >
                <div style={{ display: "flex", justifyContent: "space-between", marginBottom: 3 }}>
                  <span style={{ fontWeight: 700, color: "var(--text-primary)" }}>
                    Order #{order.id} ·{" "}
                    <span style={{ color: priorityColor(order.priority) }}>{order.priority}</span>
                  </span>
                  <span
                    className="mono"
                    style={{ color: orderStatusColor(order.status), fontWeight: 700 }}
                  >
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
                    {order.assigned_robot !== null ? `AMR-${order.assigned_robot}` : "Unassigned"}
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
              const activeOrder = orders.find(
                (o) => o.assigned_robot === robot.id && o.status !== "Completed"
              );
              const visualStatus = getEffectiveVisualStatus(robot, activeOrder);
              const badgeColor = VISUAL_STATUS_COLORS[visualStatus];
              return (
                <div
                  key={robot.id}
                  onClick={() => onSelectRobot(robot.id)}
                  style={{
                    padding: "8px 10px",
                    borderRadius: "7px",
                    background: isSelected ? "#EFF6FF" : "var(--bg-subtle)",
                    border: `1px solid ${isSelected ? "#93C5FD" : "var(--border-subtle)"}`,
                    fontSize: "11.5px",
                    cursor: "pointer",
                  }}
                >
                  <div style={{ display: "flex", justifyContent: "space-between", marginBottom: 2 }}>
                    <span style={{ fontWeight: 700, color: "var(--text-primary)" }}>
                      AMR-{robot.id}
                    </span>
                    <span className="mono" style={{ color: badgeColor, fontWeight: 700 }}>
                      {visualStatus}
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
                  padding: "7px 9px",
                  borderRadius: "7px",
                  background: "var(--bg-subtle)",
                  border: "1px solid var(--border-subtle)",
                  fontSize: "11px",
                }}
              >
                <div
                  className="mono"
                  style={{ display: "flex", justifyContent: "space-between", color: "var(--text-muted)" }}
                >
                  <span style={{ color: eventColor(ev.type), fontWeight: 700 }}>{ev.type}</span>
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
        borderRadius: "6px",
        border: active ? "1px solid var(--border-subtle)" : "1px solid transparent",
        background: active ? "#FFFFFF" : "transparent",
        color: active ? "#2563EB" : "var(--text-muted)",
        boxShadow: active ? "var(--shadow-sm)" : "none",
        fontSize: "10.5px",
        fontWeight: 700,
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
        padding: "16px",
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
      return "#DC2626";
    case "High":
      return "#D97706";
    case "Normal":
      return "#2563EB";
    default:
      return "#64748B";
  }
}

function orderStatusColor(status: string): string {
  switch (status) {
    case "Completed":
      return "#16A34A";
    case "Delivering":
      return "#2563EB";
    case "Picking":
      return "#0891B2";
    case "Assigned":
      return "#D97706";
    default:
      return "#64748B";
  }
}

function eventColor(type: string): string {
  if (type.includes("Blocked") || type.includes("Deadlock") || type.includes("Obstacle")) {
    return "#D97706";
  }
  if (type.includes("Congestion") || type.includes("Intersection")) {
    return "#DC2626";
  }
  if (type.includes("Completed") || type.includes("Resolved")) {
    return "#16A34A";
  }
  return "#2563EB";
}
