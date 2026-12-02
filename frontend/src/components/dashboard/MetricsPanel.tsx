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
        padding: "14px 16px",
        borderBottom: "1px solid var(--line)",
        display: "flex",
        flexDirection: "column",
        gap: "12px",
      }}
    >
      {/* Fleet & Orders architectural summary */}
      <div>
        <div
          style={{
            display: "flex",
            justifyContent: "space-between",
            alignItems: "baseline",
            marginBottom: "8px",
          }}
        >
          <span style={{ fontSize: "12.5px", fontWeight: 500, color: "var(--p-muted)" }}>
            Operations overview
          </span>
          <span className="mono" style={{ fontSize: "11.5px", color: "var(--p-muted)" }}>
            Util {robotUtilizationPct.toFixed(0)}%
          </span>
        </div>

        <div
          style={{
            display: "grid",
            gridTemplateColumns: "repeat(4, minmax(0, 1fr))",
            borderRadius: "var(--r-md)",
            background: "var(--p-surface)",
            border: "1px solid var(--line)",
            overflow: "hidden",
          }}
        >
          <StatCell label="Fleet" value={String(totalRobots)} />
          <StatCell label="Active" value={String(activeRobots)} tone="accent" bordered />
          <StatCell label="Idle" value={String(idleRobots)} bordered />
          <StatCell
            label="Charging"
            value={String(chargingRobots)}
            tone={chargingRobots > 0 ? "warn" : undefined}
            bordered
          />
        </div>
      </div>

      {/* Order throughput & safety */}
      <div
        style={{
          display: "grid",
          gridTemplateColumns: "repeat(4, minmax(0, 1fr))",
          gap: "8px",
          paddingBottom: "10px",
          borderBottom: "1px solid var(--line)",
        }}
      >
        <InlineStat label="Open orders" value={String(activeOrders)} />
        <InlineStat label="Completed" value={String(completedOrders)} tone="ok" />
        <InlineStat label="Avg cycle" value={`${avgCompletionTime.toFixed(1)}s`} />
        <InlineStat
          label="Collisions"
          value={String(collisionCount)}
          tone={collisionCount === 0 ? "ok" : "danger"}
        />
      </div>

      {/* Solver & planner telemetry strip */}
      <div
        className="mono"
        style={{
          display: "grid",
          gridTemplateColumns: "repeat(3, minmax(0, 1fr))",
          gap: "4px 10px",
          fontSize: "11px",
          color: "var(--p-muted)",
        }}
      >
        <span>
          Replans <strong style={{ color: "var(--p-ink)", fontWeight: 500 }}>{metrics.simulation.replan_events}</strong>
        </span>
        <span>
          Deadlocks{" "}
          <strong style={{ color: "var(--p-ink)", fontWeight: 500 }}>
            {metrics.simulation.deadlocks_resolved}/{metrics.simulation.deadlocks_detected}
          </strong>
        </span>
        <span>
          Hotspots{" "}
          <strong style={{ color: "var(--p-ink)", fontWeight: 500 }}>
            {metrics.simulation.active_congested_cells}
          </strong>
        </span>
      </div>
    </section>
  );
}

function StatCell({
  label,
  value,
  tone,
  bordered,
}: {
  label: string;
  value: string;
  tone?: "accent" | "warn";
  bordered?: boolean;
}) {
  const color =
    tone === "accent"
      ? "var(--p-accent)"
      : tone === "warn"
        ? "var(--warn)"
        : "var(--p-ink)";

  return (
    <div
      style={{
        padding: "8px 10px",
        borderLeft: bordered ? "1px solid var(--line)" : "none",
      }}
    >
      <div style={{ fontSize: "11.5px", color: "var(--p-muted)", fontWeight: 500 }}>{label}</div>
      <div
        className="tabular"
        style={{
          fontFamily: "var(--font-display)",
          fontSize: "18px",
          fontWeight: 500,
          letterSpacing: "-0.02em",
          color,
          marginTop: "2px",
        }}
      >
        {value}
      </div>
    </div>
  );
}

function InlineStat({
  label,
  value,
  tone,
}: {
  label: string;
  value: string;
  tone?: "ok" | "danger";
}) {
  const color =
    tone === "ok"
      ? "var(--ok)"
      : tone === "danger"
        ? "var(--danger)"
        : "var(--p-ink)";

  return (
    <div>
      <div style={{ fontSize: "11px", color: "var(--p-muted)", fontWeight: 500 }}>{label}</div>
      <div
        className="tabular"
        style={{
          fontFamily: "var(--font-display)",
          fontSize: "15.5px",
          fontWeight: 500,
          color,
          marginTop: "1px",
        }}
      >
        {value}
      </div>
    </div>
  );
}
