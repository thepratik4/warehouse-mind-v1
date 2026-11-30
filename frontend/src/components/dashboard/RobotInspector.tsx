import type { OrderState, RobotState } from "../../types/simulation";
import { getEffectiveVisualStatus, VISUAL_STATUS_COLORS } from "../scene/RobotAgent";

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
  const visualStatus = robot ? getEffectiveVisualStatus(robot, activeOrder ?? undefined) : "Idle";
  const statusColor = VISUAL_STATUS_COLORS[visualStatus];

  const routePreview =
    robot && robot.route.length > 0
      ? robot.route
          .slice(0, 4)
          .map((wp) => `(${wp.x},${wp.y})`)
          .join(" → ") + (robot.route.length > 4 ? ` … (+${robot.route.length - 4})` : "")
      : "No active waypoints";

  return (
    <section
      style={{
        padding: "11px 14px",
        borderBottom: "1px solid var(--border-subtle)",
      }}
    >
      <div
        style={{
          display: "flex",
          justifyContent: "space-between",
          alignItems: "center",
          marginBottom: "7px",
        }}
      >
        <span
          style={{
            fontSize: "10.5px",
            fontWeight: 700,
            letterSpacing: "0.06em",
            color: "var(--text-muted)",
            textTransform: "uppercase",
          }}
        >
          Robot Inspector
        </span>
        {robot && (
          <button
            type="button"
            onClick={onClearSelection}
            style={{
              background: "transparent",
              border: "none",
              color: "var(--accent-primary)",
              fontSize: "11px",
              fontWeight: 600,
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
            borderRadius: "8px",
            background: "var(--bg-subtle)",
            border: "1px dashed var(--border-strong)",
            fontSize: "12px",
            color: "var(--text-muted)",
            textAlign: "center",
          }}
        >
          Select an AMR in the 3D warehouse or Fleet tab to inspect route & telemetry.
        </div>
      ) : (
        <div
          style={{
            padding: "10px",
            borderRadius: "8px",
            background: "var(--bg-subtle)",
            border: "1px solid #BFDBFE",
            fontSize: "12px",
            display: "flex",
            flexDirection: "column",
            gap: "7px",
          }}
        >
          <div style={{ display: "flex", justifyContent: "space-between", alignItems: "center" }}>
            <span style={{ fontWeight: 700, color: "var(--text-primary)" }}>AMR-{robot.id}</span>
            <span
              className="mono"
              style={{
                fontSize: "10.5px",
                fontWeight: 700,
                padding: "2px 8px",
                borderRadius: "999px",
                background: `${statusColor}1A`,
                color: statusColor,
                border: `1px solid ${statusColor}44`,
              }}
            >
              {visualStatus}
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
            <span>Dist Left: {robot.remaining_waypoints} cells</span>
            <span>Traveled: {robot.total_cells_traveled} cells</span>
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
              <span style={{ color: "var(--text-muted)", fontWeight: 500 }}>Battery</span>
              <span className="mono" style={{ fontWeight: 600 }}>
                {robot.battery_percentage.toFixed(1)}%
              </span>
            </div>
            <div
              style={{
                height: 6,
                borderRadius: 999,
                background: "#E2E8F0",
                overflow: "hidden",
              }}
            >
              <div
                style={{
                  width: `${Math.max(0, Math.min(100, robot.battery_percentage))}%`,
                  height: "100%",
                  background:
                    robot.battery_percentage > 35
                      ? "#16A34A"
                      : robot.battery_percentage > 15
                        ? "#F59E0B"
                        : "#DC2626",
                }}
              />
            </div>
          </div>

          {/* Assigned task + planned route */}
          <div
            style={{
              padding: "7px 8px",
              borderRadius: "6px",
              background: "#FFFFFF",
              border: "1px solid var(--border-subtle)",
              fontSize: "11px",
              color: "var(--text-secondary)",
              display: "flex",
              flexDirection: "column",
              gap: "3px",
            }}
          >
            {activeOrder ? (
              <div>
                <div style={{ fontWeight: 600, color: "var(--text-primary)" }}>
                  Task: Order #{activeOrder.id} · {activeOrder.status} ({activeOrder.priority})
                </div>
                <div className="mono" style={{ color: "var(--text-muted)", fontSize: "10.5px" }}>
                  P({activeOrder.pickup_location.x},{activeOrder.pickup_location.y}) → D(
                  {activeOrder.drop_off_location.x},{activeOrder.drop_off_location.y})
                </div>
              </div>
            ) : (
              <span>Task: No active order assigned</span>
            )}
            <div className="mono" style={{ color: "#2563EB", fontSize: "10px" }}>
              Route: {routePreview}
            </div>
          </div>

          <button
            type="button"
            onClick={() => onToggleAvailability(robot.id, !robot.available)}
            style={{
              padding: "6px 8px",
              borderRadius: "6px",
              border: `1px solid ${robot.available ? "#FECACA" : "#BBF7D0"}`,
              background: robot.available ? "#FEF2F2" : "#F0FDF4",
              color: robot.available ? "#DC2626" : "#15803D",
              fontSize: "11px",
              fontWeight: 600,
              cursor: "pointer",
            }}
          >
            {robot.available ? "Mark Robot Offline" : "Bring Robot Online"}
          </button>
        </div>
      )}
    </section>
  );
}
