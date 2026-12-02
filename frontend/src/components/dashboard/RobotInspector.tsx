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
          .join(" → ") + (robot.route.length > 4 ? ` (+${robot.route.length - 4})` : "")
      : "No active path";

  return (
    <section
      style={{
        padding: "12px 16px",
        borderBottom: "1px solid var(--line)",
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
        <span style={{ fontSize: "12.5px", fontWeight: 500, color: "var(--p-muted)" }}>
          Robot inspector
        </span>
        {robot && (
          <button
            type="button"
            className="wm-btn wm-btn--compact"
            onClick={onClearSelection}
          >
            Clear
          </button>
        )}
      </div>

      {!robot ? (
        <div
          style={{
            padding: "12px",
            borderRadius: "var(--r-md)",
            background: "var(--p-surface)",
            border: "1px dashed var(--line-strong)",
            fontSize: "12.5px",
            color: "var(--p-muted)",
            textAlign: "center",
          }}
        >
          Click an AMR in the 3D warehouse or Fleet list to inspect route and telemetry.
        </div>
      ) : (
        <div
          style={{
            padding: "11px 12px",
            borderRadius: "var(--r-md)",
            background: "var(--p-surface)",
            border: "1px solid var(--line-strong)",
            fontSize: "12.5px",
            display: "flex",
            flexDirection: "column",
            gap: "9px",
          }}
        >
          <div style={{ display: "flex", justifyContent: "space-between", alignItems: "center" }}>
            <span
              style={{
                fontFamily: "var(--font-display)",
                fontWeight: 500,
                fontSize: "14px",
                color: "var(--p-ink)",
              }}
            >
              AMR-{robot.id}
            </span>
            <span
              style={{
                display: "inline-flex",
                alignItems: "center",
                gap: "6px",
                fontSize: "12px",
                fontWeight: 500,
                color: statusColor,
              }}
            >
              <span
                style={{
                  width: 7,
                  height: 7,
                  borderRadius: "50%",
                  backgroundColor: statusColor,
                }}
              />
              <span>{visualStatus}</span>
            </span>
          </div>

          <div
            className="mono"
            style={{
              display: "grid",
              gridTemplateColumns: "1fr 1fr",
              gap: "4px 10px",
              fontSize: "11.5px",
              color: "var(--p-muted)",
            }}
          >
            <span>
              Pos <strong style={{ color: "var(--p-ink)", fontWeight: 500 }}>({robot.position.x}, {robot.position.y})</strong>
            </span>
            <span>
              Dest{" "}
              <strong style={{ color: "var(--p-ink)", fontWeight: 500 }}>
                {robot.destination ? `(${robot.destination.x}, ${robot.destination.y})` : "None"}
              </strong>
            </span>
            <span>
              Remaining{" "}
              <strong style={{ color: "var(--p-ink)", fontWeight: 500 }}>{robot.remaining_waypoints} cells</strong>
            </span>
            <span>
              Traveled{" "}
              <strong style={{ color: "var(--p-ink)", fontWeight: 500 }}>{robot.total_cells_traveled} cells</strong>
            </span>
          </div>

          {/* Battery meter */}
          <div>
            <div
              style={{
                display: "flex",
                justifyContent: "space-between",
                fontSize: "11.5px",
                marginBottom: "4px",
              }}
            >
              <span style={{ color: "var(--p-muted)" }}>Battery</span>
              <span className="mono" style={{ fontWeight: 500, color: "var(--p-ink)" }}>
                {robot.battery_percentage.toFixed(1)}%
              </span>
            </div>
            <div
              style={{
                height: 5,
                borderRadius: 2,
                background: "var(--p-panel)",
                border: "1px solid var(--line)",
                overflow: "hidden",
              }}
            >
              <div
                style={{
                  width: `${Math.max(0, Math.min(100, robot.battery_percentage))}%`,
                  height: "100%",
                  background:
                    robot.battery_percentage > 35
                      ? "var(--ok)"
                      : robot.battery_percentage > 15
                        ? "var(--warn)"
                        : "var(--danger)",
                }}
              />
            </div>
          </div>

          {/* Task & route details */}
          <div
            style={{
              padding: "8px 9px",
              borderRadius: "var(--r-sm)",
              background: "var(--p-panel)",
              border: "1px solid var(--line)",
              fontSize: "11.5px",
              color: "var(--p-muted)",
              display: "flex",
              flexDirection: "column",
              gap: "3px",
            }}
          >
            {activeOrder ? (
              <>
                <div style={{ fontWeight: 500, color: "var(--p-ink)" }}>
                  Order #{activeOrder.id} · {activeOrder.status} ({activeOrder.priority})
                </div>
                <div className="mono" style={{ fontSize: "11px" }}>
                  P({activeOrder.pickup_location.x},{activeOrder.pickup_location.y}) → D(
                  {activeOrder.drop_off_location.x},{activeOrder.drop_off_location.y})
                </div>
              </>
            ) : (
              <span>No active order assigned</span>
            )}
            <div className="mono" style={{ color: "var(--p-accent)", fontSize: "11px" }}>
              Path: {routePreview}
            </div>
          </div>

          <button
            type="button"
            className={`wm-btn wm-btn--compact ${robot.available ? "wm-btn--danger" : "wm-btn--primary"}`}
            onClick={() => onToggleAvailability(robot.id, !robot.available)}
          >
            {robot.available ? "Take AMR offline" : "Restore AMR online"}
          </button>
        </div>
      )}
    </section>
  );
}
