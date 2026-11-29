import type { SimulationState } from "../../types/simulation";

interface MetricsPanelProps {
  state: SimulationState;
}

export function MetricsPanel({ state }: MetricsPanelProps) {
  const { robots, orders, metrics } = state;
  const totalRobots = robots.length;
  const activeRobots = robots.filter(
    (r) => r.status === "Moving" || r.status === "Waiting"
  ).length;
  const idleRobots = robots.filter((r) => r.status === "Idle").length;
  const chargingRobots = robots.filter((r) => r.status === "Charging").length;

  const activeOrders = orders.filter((o) => o.status !== "Completed").length;
  const completedOrders = metrics.scheduler.orders_completed;
  const avgCompletionTime = metrics.scheduler.average_completion_time;
  const collisionCount = metrics.simulation.total_collisions;
  const robotUtilizationPct = metrics.scheduler.robot_utilization * 100;

  return (
    <section
      style={{
        padding: "11px 14px",
        borderBottom: "1px solid var(--border-subtle)",
      }}
    >
      <div
        style={{
          fontSize: "11px",
          fontWeight: 700,
          letterSpacing: "0.08em",
          color: "var(--text-secondary)",
          marginBottom: "8px",
          textTransform: "uppercase",
        }}
      >
        Live Operations Telemetry
      </div>

      <div
        style={{
          display: "grid",
          gridTemplateColumns: "repeat(3, minmax(0, 1fr))",
          gap: "7px",
        }}
      >
        <KpiCard label="Total Robots" value={String(totalRobots)} />
        <KpiCard label="Active" value={String(activeRobots)} accent="#22d3ee" />
        <KpiCard label="Idle" value={String(idleRobots)} accent="#94a3b8" />
        <KpiCard label="Charging" value={String(chargingRobots)} accent="#10b981" />
        <KpiCard label="Active Orders" value={String(activeOrders)} accent="#f59e0b" />
        <KpiCard label="Completed" value={String(completedOrders)} accent="#34d399" />
        <KpiCard label="Avg Completion" value={`${avgCompletionTime.toFixed(1)}s`} />
        <KpiCard
          label="Collisions"
          value={String(collisionCount)}
          accent={collisionCount === 0 ? "#10b981" : "#ef4444"}
        />
        <KpiCard
          label="Utilization"
          value={`${robotUtilizationPct.toFixed(1)}%`}
          accent="#38bdf8"
        />
      </div>

      <div
        className="mono"
        style={{
          display: "grid",
          gridTemplateColumns: "1fr 1fr",
          gap: "3px 8px",
          marginTop: "8px",
          padding: "6px 8px",
          borderRadius: "6px",
          background: "rgba(9, 13, 19, 0.55)",
          border: "1px solid var(--border-subtle)",
          fontSize: "10.5px",
          color: "var(--text-secondary)",
        }}
      >
        <span>Replans: {metrics.simulation.replan_events}</span>
        <span>Obs Detect: {metrics.simulation.obstacle_detections}</span>
        <span>Hotspots: {metrics.simulation.active_congested_cells}</span>
        <span>Junctions: {metrics.simulation.intersection_arbitrations}</span>
        <span>
          Deadlocks: {metrics.simulation.deadlocks_resolved}/
          {metrics.simulation.deadlocks_detected}
        </span>
        <span>Reassigned: {metrics.scheduler.orders_reassigned}</span>
      </div>
    </section>
  );
}

function KpiCard({
  label,
  value,
  accent,
}: {
  label: string;
  value: string;
  accent?: string;
}) {
  return (
    <div
      style={{
        padding: "7px 8px",
        borderRadius: "6px",
        background: "var(--bg-elevated)",
        border: "1px solid var(--border-subtle)",
      }}
    >
      <div style={{ fontSize: "10px", color: "var(--text-muted)", marginBottom: "2px" }}>
        {label}
      </div>
      <div
        className="mono"
        style={{
          fontSize: "14px",
          fontWeight: 700,
          color: accent ?? "var(--text-primary)",
        }}
      >
        {value}
      </div>
    </div>
  );
}
