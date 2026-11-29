import { useState } from "react";
import type { SimulationState } from "../../types/simulation";

interface AdvancedControlsPanelProps {
  state: SimulationState;
  scenarios: string[];
  isBusy: boolean;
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

export function AdvancedControlsPanel({
  state,
  scenarios,
  isBusy,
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
}: AdvancedControlsPanelProps) {
  const [aisleRow, setAisleRow] = useState<number>(7);
  const maxRow = Math.max(2, state.warehouse.height - 2);

  return (
    <div
      style={{
        display: "flex",
        flexDirection: "column",
        gap: "10px",
        fontSize: "11.5px",
        padding: "2px 0",
      }}
    >
      {/* Scenario selector */}
      <ControlBlock title="Warehouse Scenario">
        <select
          value={state.active_scenario}
          disabled={isBusy}
          onChange={(e) => onLoadScenario(e.target.value)}
          style={selectStyle}
        >
          {!scenarios.includes(state.active_scenario) && (
            <option value={state.active_scenario}>{state.active_scenario}</option>
          )}
          {scenarios.map((name) => (
            <option key={name} value={name}>
              {name}
            </option>
          ))}
        </select>
      </ControlBlock>

      {/* Fleet size & Robot speed */}
      <ControlBlock title={`Fleet Size (${state.robots.length} AMRs)`}>
        <div style={{ display: "flex", gap: "6px", flexWrap: "wrap" }}>
          {[5, 10, 15, 20].map((size) => (
            <ActionBtn
              key={size}
              active={state.robots.length === size}
              label={`${size} AMRs`}
              disabled={isBusy}
              onClick={() => onSetFleetSize(size)}
            />
          ))}
        </div>
      </ControlBlock>

      <ControlBlock
        title={`Robot Speed (${state.robot_speed_multiplier.toFixed(1)} cells/s)`}
      >
        <input
          type="range"
          min={0.5}
          max={3.0}
          step={0.5}
          value={state.robot_speed_multiplier}
          disabled={isBusy}
          onChange={(e) => onSetFleetSpeed(Number(e.target.value))}
          style={{ width: "100%", accentColor: "#22d3ee" }}
        />
      </ControlBlock>

      {/* Order arrival rate & Emergency priority order */}
      <ControlBlock
        title={`Order Arrival Rate (${state.order_arrival_rate.toFixed(2)} / step)`}
      >
        <input
          type="range"
          min={0}
          max={2.0}
          step={0.1}
          value={state.order_arrival_rate}
          disabled={isBusy}
          onChange={(e) => onSetArrivalRate(Number(e.target.value))}
          style={{ width: "100%", accentColor: "#10b981", marginBottom: 6 }}
        />
        <ActionBtn
          accent="crimson"
          label="Dispatch Emergency Critical Order"
          disabled={isBusy}
          onClick={onSpawnEmergencyOrder}
        />
      </ControlBlock>

      {/* Dynamic obstacles & Aisle disable */}
      <ControlBlock title="Dynamic Obstacles & Aisles">
        <div style={{ display: "flex", gap: "6px", marginBottom: 6 }}>
          <ActionBtn
            accent="amber"
            label="+3 Random Obstacles"
            disabled={isBusy}
            onClick={() => onSpawnObstacles(3)}
          />
          <ActionBtn
            label="Clear All"
            disabled={isBusy}
            onClick={onClearObstacles}
          />
        </div>

        <div style={{ display: "flex", gap: "6px", alignItems: "center" }}>
          <span style={{ color: "var(--text-muted)", fontSize: "11px" }}>Row Y:</span>
          <input
            type="number"
            min={1}
            max={maxRow}
            value={aisleRow}
            onChange={(e) => setAisleRow(Math.max(1, Math.min(maxRow, Number(e.target.value))))}
            style={{
              width: 52,
              padding: "4px 6px",
              borderRadius: "4px",
              border: "1px solid var(--border-subtle)",
              background: "#0b111a",
              color: "var(--text-primary)",
            }}
          />
          <ActionBtn
            accent="amber"
            label="Disable Aisle"
            disabled={isBusy}
            onClick={() => onDisableAisle(aisleRow)}
          />
          <ActionBtn
            label="Enable"
            disabled={isBusy}
            onClick={() => onEnableAisle(aisleRow)}
          />
        </div>
      </ControlBlock>

      {/* Charging fault simulation */}
      <ControlBlock title="Charging Station Fault Injection">
        <div style={{ display: "flex", gap: "6px" }}>
          <ActionBtn
            accent="amber"
            label="Block Charging Station"
            disabled={isBusy}
            onClick={onBlockCharger}
          />
          <ActionBtn
            label="Unblock Chargers"
            disabled={isBusy}
            onClick={onUnblockChargers}
          />
        </div>
      </ControlBlock>
    </div>
  );
}

function ControlBlock({
  title,
  children,
}: {
  title: string;
  children: React.ReactNode;
}) {
  return (
    <div
      style={{
        padding: "8px 9px",
        borderRadius: "6px",
        background: "var(--bg-elevated)",
        border: "1px solid var(--border-subtle)",
      }}
    >
      <div
        style={{
          fontSize: "10.5px",
          fontWeight: 600,
          color: "var(--text-secondary)",
          marginBottom: "6px",
        }}
      >
        {title}
      </div>
      {children}
    </div>
  );
}

function ActionBtn({
  label,
  onClick,
  disabled,
  active,
  accent,
}: {
  label: string;
  onClick: () => void;
  disabled?: boolean;
  active?: boolean;
  accent?: "amber" | "crimson";
}) {
  let bg = "#0f1723";
  let border = "var(--border-subtle)";
  let color = "var(--text-primary)";

  if (active) {
    bg = "rgba(34, 211, 238, 0.16)";
    border = "rgba(34, 211, 238, 0.55)";
    color = "#22d3ee";
  } else if (accent === "amber") {
    bg = "rgba(245, 158, 11, 0.14)";
    border = "rgba(245, 158, 11, 0.45)";
    color = "#fbbf24";
  } else if (accent === "crimson") {
    bg = "rgba(239, 68, 68, 0.15)";
    border = "rgba(239, 68, 68, 0.5)";
    color = "#fca5a5";
  }

  return (
    <button
      type="button"
      disabled={disabled}
      onClick={onClick}
      style={{
        flex: 1,
        padding: "5px 7px",
        borderRadius: "5px",
        border: `1px solid ${border}`,
        background: bg,
        color,
        fontSize: "11px",
        fontWeight: 600,
        cursor: disabled ? "not-allowed" : "pointer",
        opacity: disabled ? 0.55 : 1,
        whiteSpace: "nowrap",
      }}
    >
      {label}
    </button>
  );
}

const selectStyle: React.CSSProperties = {
  width: "100%",
  padding: "6px 8px",
  borderRadius: "5px",
  border: "1px solid var(--border-subtle)",
  background: "#0b111a",
  color: "var(--text-primary)",
  fontSize: "12px",
};
