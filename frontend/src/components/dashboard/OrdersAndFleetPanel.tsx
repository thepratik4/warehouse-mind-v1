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

const TABS = ["controls", "orders", "fleet", "events"] as const;
type TabKey = (typeof TABS)[number];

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
  const [tab, setTab] = useState<TabKey>("controls");
  const { robots, orders, recent_events: recentEvents } = state;
  const activeIndex = TABS.indexOf(tab);

  return (
    <section
      style={{
        display: "flex",
        flexDirection: "column",
        flex: 1,
        minHeight: 0,
        padding: "12px 16px",
      }}
    >
      {/* Sliding ink indicator tab bar (taste-skill motion spec) */}
      <div className="wm-tabs" role="tablist" style={{ marginBottom: "10px" }}>
        <div
          className="wm-tabs__indicator"
          style={{ transform: `translateX(${activeIndex * 100}%)` }}
        />
        <button
          type="button"
          role="tab"
          aria-selected={tab === "controls"}
          className="wm-tabs__btn"
          data-active={tab === "controls"}
          onClick={() => setTab("controls")}
        >
          Controls
        </button>
        <button
          type="button"
          role="tab"
          aria-selected={tab === "orders"}
          className="wm-tabs__btn"
          data-active={tab === "orders"}
          onClick={() => setTab("orders")}
        >
          Orders ({orders.length})
        </button>
        <button
          type="button"
          role="tab"
          aria-selected={tab === "fleet"}
          className="wm-tabs__btn"
          data-active={tab === "fleet"}
          onClick={() => setTab("fleet")}
        >
          Fleet ({robots.length})
        </button>
        <button
          type="button"
          role="tab"
          aria-selected={tab === "events"}
          className="wm-tabs__btn"
          data-active={tab === "events"}
          onClick={() => setTab("events")}
        >
          Logs ({recentEvents.length})
        </button>
      </div>

      <div
        style={{
          flex: 1,
          overflowY: "auto",
          display: "flex",
          flexDirection: "column",
          gap: "7px",
          paddingRight: "2px",
        }}
      >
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
                className={`wm-row-card ${
                  order.assigned_robot !== null ? "wm-row-card--clickable" : ""
                }`}
                onClick={() => {
                  if (order.assigned_robot !== null) {
                    onSelectRobot(order.assigned_robot);
                  }
                }}
                style={{ fontSize: "12px" }}
              >
                <div style={{ display: "flex", justifyContent: "space-between", marginBottom: 3 }}>
                  <span style={{ fontWeight: 500, color: "var(--p-ink)" }}>
                    Order #{order.id} ·{" "}
                    <span style={{ color: priorityColor(order.priority) }}>{order.priority}</span>
                  </span>
                  <span
                    className="mono"
                    style={{ color: orderStatusColor(order.status), fontWeight: 500, fontSize: "11.5px" }}
                  >
                    {order.status}
                  </span>
                </div>
                <div
                  className="mono"
                  style={{
                    display: "flex",
                    justifyContent: "space-between",
                    color: "var(--p-muted)",
                    fontSize: "11px",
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
            <EmptyHint text="No robots spawned. Use Controls or Spawn AMR." />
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
                  className={`wm-row-card wm-row-card--clickable ${
                    isSelected ? "wm-row-card--selected" : ""
                  }`}
                  onClick={() => onSelectRobot(robot.id)}
                  style={{ fontSize: "12px" }}
                >
                  <div style={{ display: "flex", justifyContent: "space-between", marginBottom: 3 }}>
                    <span style={{ fontWeight: 500, color: "var(--p-ink)" }}>AMR-{robot.id}</span>
                    <span
                      style={{
                        display: "inline-flex",
                        alignItems: "center",
                        gap: "5px",
                        fontSize: "11.5px",
                        fontWeight: 500,
                        color: badgeColor,
                      }}
                    >
                      <span
                        style={{
                          width: 6,
                          height: 6,
                          borderRadius: "50%",
                          backgroundColor: badgeColor,
                        }}
                      />
                      <span>{visualStatus}</span>
                    </span>
                  </div>
                  <div
                    className="mono"
                    style={{
                      display: "flex",
                      justifyContent: "space-between",
                      color: "var(--p-muted)",
                      fontSize: "11px",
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
              <div key={ev.id} className="wm-row-card" style={{ fontSize: "11.5px" }}>
                <div
                  className="mono"
                  style={{
                    display: "flex",
                    justifyContent: "space-between",
                    color: "var(--p-muted)",
                    fontSize: "11px",
                  }}
                >
                  <span style={{ color: eventColor(ev.type), fontWeight: 500 }}>{ev.type}</span>
                  <span>t={ev.timestep}</span>
                </div>
                <div style={{ color: "var(--p-ink)", marginTop: 2 }}>{ev.message}</div>
              </div>
            ))
          ))}
      </div>
    </section>
  );
}

function EmptyHint({ text }: { text: string }) {
  return (
    <div
      style={{
        padding: "18px 12px",
        textAlign: "center",
        fontSize: "12.5px",
        color: "var(--p-muted)",
      }}
    >
      {text}
    </div>
  );
}

function priorityColor(priority: string): string {
  switch (priority) {
    case "Critical":
      return "var(--danger)";
    case "High":
      return "var(--warn)";
    case "Normal":
      return "var(--p-accent)";
    default:
      return "var(--p-muted)";
  }
}

function orderStatusColor(status: string): string {
  switch (status) {
    case "Completed":
      return "var(--ok)";
    case "Delivering":
      return "var(--p-accent)";
    case "Picking":
      return "#0284c7";
    case "Assigned":
      return "var(--warn)";
    default:
      return "var(--p-muted)";
  }
}

function eventColor(type: string): string {
  if (type.includes("Blocked") || type.includes("Deadlock") || type.includes("Obstacle")) {
    return "var(--warn)";
  }
  if (type.includes("Congestion") || type.includes("Intersection")) {
    return "var(--danger)";
  }
  if (type.includes("Completed") || type.includes("Resolved")) {
    return "var(--ok)";
  }
  return "var(--p-accent)";
}
