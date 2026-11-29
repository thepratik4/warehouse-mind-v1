import type { OrderState, RobotState } from "../../types/simulation";

interface RobotInspectorProps {
  robot: RobotState | null;
  activeOrder: OrderState | null;
  onToggleAvailability: (robotId: number, available: boolean) => void;
  onClearSelection: () => void;
}

export function RobotInspector({
  robot,
  activeOrder,
  onToggleAvailability,
  onClearSelection,
}: RobotInspectorProps) {
  return (
    <section
      style={{
        padding: "12px 14px",
        borderBottom: "1px solid var(--border-subtle)",
      }}
    >
      <div
        style={{
          display: "flex",
          justifyContent: "space-between",
          alignItems: "center",
          marginBottom: "8px",
        }}
      >
        <span
          style={{
            fontSize: "11px",
            fontWeight: 700,
            letterSpacing: "0.08em",
            color: "var(--text-secondary)",
            textTransform: "uppercase",
          }}
        >
          AMR Inspector
        </span>
        {robot && (
          <button
            type="button"
            onClick={onClearSelection}
            style={{
              background: "transparent",
              border: "none",
              color: "var(--text-muted)",
              fontSize: "11px",
              cursor: "pointer",
            }}
          >
            Clear
          </button>
        )}
      </div>

      {!robot ? (
        <div
          style={{
            padding: "12px",
            borderRadius: "6px",
            background: "rgba(9, 13, 19, 0.45)",
            border: "1px dashed var(--border-subtle)",
            fontSize: "12px",
            color: "var(--text-muted)",
            textAlign: "center",
          }}
        >
          Click any robot in the 3D scene or fleet list to inspect its route & task.
        </div>
      ) : (
        <div
          style={{
            padding: "10px",
            borderRadius: "6px",
            background: "var(--bg-elevated)",
            border: "1px solid rgba(34, 211, 238, 0.35)",
            fontSize: "12px",
            display: "flex",
            flexDirection: "column",
            gap: "7px",
          }}
        >
          <div style={{ display: "flex", justifyContent: "space-between", alignItems: "center" }}>
            <span style={{ fontWeight: 700, color: "#22d3ee" }}>Robot #{robot.id}</span>
            <span
              className="mono"
              style={{
                fontSize: "11px",
                padding: "2px 7px",
                borderRadius: "4px",
                background: "rgba(34, 211, 238, 0.14)",
                color: "#67e8f9",
              }}
            >
              {robot.status}
            </span>
          </div>

          <div
            className="mono"
            style={{
              display: "grid",
              gridTemplateColumns: "1fr 1fr",
              gap: "4px 8px",
              fontSize: "11px",
              color: "var(--text-secondary)",
            }}
          >
            <span>
              Pos: ({robot.position.x}, {robot.position.y})
            </span>
            <span>
              Dest:{" "}
              {robot.destination
                ? `(${robot.destination.x}, ${robot.destination.y})`
                : "None"}
            </span>
            <span>Speed: {robot.movement_speed.toFixed(1)} c/s</span>
            <span>Waypoints: {robot.remaining_waypoints}</span>
            <span>Traveled: {robot.total_cells_traveled}</span>
            <span>Completed: {robot.completed_orders_count}</span>
          </div>

          {/* Battery meter */}
          <div>
            <div
              style={{
                display: "flex",
                justifyContent: "space-between",
                fontSize: "11px",
                marginBottom: "3px",
              }}
            >
              <span style={{ color: "var(--text-muted)" }}>Battery</span>
              <span className="mono">{robot.battery_percentage.toFixed(1)}%</span>
            </div>
            <div
              style={{
                height: 6,
                borderRadius: 3,
                background: "#0b111a",
                overflow: "hidden",
              }}
            >
              <div
                style={{
                  width: `${Math.max(0, Math.min(100, robot.battery_percentage))}%`,
                  height: "100%",
                  background:
                    robot.battery_percentage > 35
                      ? "#10b981"
                      : robot.battery_percentage > 15
                        ? "#f59e0b"
                        : "#ef4444",
                }}
              />
            </div>
          </div>

          {/* Current task */}
          <div
            style={{
              padding: "6px 8px",
              borderRadius: "4px",
              background: "rgba(9, 13, 19, 0.55)",
              fontSize: "11px",
              color: "var(--text-secondary)",
            }}
          >
            {activeOrder ? (
              <div>
                <div style={{ fontWeight: 600, color: "var(--text-primary)" }}>
                  Order #{activeOrder.id} · {activeOrder.status} ({activeOrder.priority})
                </div>
                <div className="mono" style={{ color: "var(--text-muted)", marginTop: 2 }}>
                  Pickup ({activeOrder.pickup_location.x}, {activeOrder.pickup_location.y}) → Drop (
                  {activeOrder.drop_off_location.x}, {activeOrder.drop_off_location.y})
                </div>
              </div>
            ) : (
              <span>No active order assigned</span>
            )}
          </div>

          <button
            type="button"
            onClick={() => onToggleAvailability(robot.id, !robot.available)}
            style={{
              padding: "5px 8px",
              borderRadius: "5px",
              border: `1px solid ${
                robot.available ? "rgba(239, 68, 68, 0.45)" : "rgba(16, 185, 129, 0.45)"
              }`,
              background: robot.available
                ? "rgba(239, 68, 68, 0.12)"
                : "rgba(16, 185, 129, 0.12)",
              color: robot.available ? "#fca5a5" : "#6ee7b7",
              fontSize: "11px",
              fontWeight: 600,
              cursor: "pointer",
            }}
          >
            {robot.available ? "Mark Robot Offline (Test Reassign)" : "Bring Robot Online"}
          </button>
        </div>
      )}
    </section>
  );
}
