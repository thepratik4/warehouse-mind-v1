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
        padding: "12px 14px",
        borderBottom: "1px solid var(--border-subtle)",
        display: "flex",
        flexDirection: "column",
        gap: "10px",
      }}
    >
      {/* Fleet Overview */}
      <div>
        <SectionTitle title="Fleet Overview" />
        <div style={{ display: "grid", gridTemplateColumns: "repeat(4, minmax(0, 1fr))", gap: "6px" }}>
          <KpiCard label="Total" value={String(totalRobots)} />
          <KpiCard label="Active" value={String(activeRobots)} accent="#2563EB" />
          <KpiCard label="Idle" value={String(idleRobots)} accent="#64748B" />
          <KpiCard label="Charging" value={String(chargingRobots)} accent="#F59E0B" />
        </div>
      </div>

      {/* Order Statistics */}
      <div>
        <SectionTitle title="Order Statistics" />
        <div style={{ display: "grid", gridTemplateColumns: "repeat(3, minmax(0, 1fr))", gap: "6px" }}>
          <KpiCard label="Active" value={String(activeOrders)} accent="#2563EB" />
          <KpiCard label="Completed" value={String(completedOrders)} accent="#16A34A" />
          <KpiCard label="Avg Time" value={`${avgCompletionTime.toFixed(1)}s`} />
        </div>
      </div>

      {/* Performance */}
      <div>
        <SectionTitle title="Performance" />
        <div style={{ display: "grid", gridTemplateColumns: "repeat(2, minmax(0, 1fr))", gap: "6px" }}>
          <KpiCard
            label="Collisions"
            value={String(collisionCount)}
            accent={collisionCount === 0 ? "#16A34A" : "#DC2626"}
          />
          <KpiCard
            label="Robot Utilization"
            value={`${robotUtilizationPct.toFixed(1)}%`}
            accent="#2563EB"
          />
        </div>

        <div
          className="mono"
          style={{
            display: "grid",
            gridTemplateColumns: "1fr 1fr 1fr",
            gap: "4px 8px",
            marginTop: "6px",
            padding: "6px 9px",
            borderRadius: "7px",
            background: "var(--bg-subtle)",
            border: "1px solid var(--border-subtle)",
            fontSize: "10.5px",
            color: "var(--text-secondary)",
          }}
        >
          <span>Replans: {metrics.simulation.replan_events}</span>
          <span>
            Deadlocks: {metrics.simulation.deadlocks_resolved}/{metrics.simulation.deadlocks_detected}
          </span>
          <span>Hotspots: {metrics.simulation.active_congested_cells}</span>
        </div>
      </div>
    </section>
  );
}

function SectionTitle({ title }: { title: string }) {
  return (
    <div
      style={{
        fontSize: "10.5px",
        fontWeight: 700,
        letterSpacing: "0.06em",
        color: "var(--text-muted)",
        marginBottom: "5px",
        textTransform: "uppercase",
      }}
    >
      {title}
    </div>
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
        borderRadius: "7px",
        background: "var(--bg-subtle)",
        border: "1px solid var(--border-subtle)",
      }}
    >
      <div style={{ fontSize: "10px", color: "var(--text-muted)", marginBottom: "2px", fontWeight: 500 }}>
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
