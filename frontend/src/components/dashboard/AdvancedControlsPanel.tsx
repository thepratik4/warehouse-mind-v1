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
        fontSize: "12px",
      }}
    >
      <ControlSection title="Warehouse scenario">
        <select
          className="wm-select"
          value={state.active_scenario}
          disabled={isBusy}
          onChange={(e) => onLoadScenario(e.target.value)}
          style={{ width: "100%" }}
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
      </ControlSection>

      <ControlSection title={`Fleet size (${state.robots.length} AMRs)`}>
        <div style={{ display: "grid", gridTemplateColumns: "repeat(4, minmax(0, 1fr))", gap: "6px" }}>
          {[5, 10, 15, 20].map((size) => (
            <button
              key={size}
              type="button"
              className={`wm-btn wm-btn--compact ${
                state.robots.length === size ? "wm-btn--active" : ""
              }`}
              disabled={isBusy}
              onClick={() => onSetFleetSize(size)}
            >
              {size}
            </button>
          ))}
        </div>
      </ControlSection>

      <ControlSection
        title="Travel speed"
        rightLabel={`${state.robot_speed_multiplier.toFixed(1)} c/s`}
      >
        <input
          type="range"
          min={0.5}
          max={3.0}
          step={0.5}
          value={state.robot_speed_multiplier}
          disabled={isBusy}
          onChange={(e) => onSetFleetSpeed(Number(e.target.value))}
          style={{ width: "100%", accentColor: "var(--p-accent)", cursor: "pointer" }}
        />
      </ControlSection>

      <ControlSection
        title="Order arrival rate"
        rightLabel={`${state.order_arrival_rate.toFixed(2)} / step`}
      >
        <input
          type="range"
          min={0}
          max={2.0}
          step={0.1}
          value={state.order_arrival_rate}
          disabled={isBusy}
          onChange={(e) => onSetArrivalRate(Number(e.target.value))}
          style={{
            width: "100%",
            accentColor: "var(--p-accent)",
            marginBottom: "8px",
            cursor: "pointer",
          }}
        />
        <button
          type="button"
          className="wm-btn wm-btn--compact wm-btn--danger"
          disabled={isBusy}
          onClick={onSpawnEmergencyOrder}
          style={{ width: "100%" }}
        >
          Dispatch emergency order
        </button>
      </ControlSection>

      <ControlSection title="Obstacles & aisle closures">
        <div style={{ display: "grid", gridTemplateColumns: "1fr 1fr", gap: "6px", marginBottom: "8px" }}>
          <button
            type="button"
            className="wm-btn wm-btn--compact wm-btn--warn"
            disabled={isBusy}
            onClick={() => onSpawnObstacles(3)}
          >
            +3 Obstacles
          </button>
          <button
            type="button"
            className="wm-btn wm-btn--compact"
            disabled={isBusy}
            onClick={onClearObstacles}
          >
            Clear all
          </button>
        </div>

        <div style={{ display: "flex", gap: "6px", alignItems: "center" }}>
          <span style={{ color: "var(--p-muted)", fontSize: "11.5px", whiteSpace: "nowrap" }}>
            Row Y
          </span>
          <input
            type="number"
            className="wm-input"
            min={1}
            max={maxRow}
            value={aisleRow}
            onChange={(e) => setAisleRow(Math.max(1, Math.min(maxRow, Number(e.target.value))))}
            style={{ width: 56, height: 28 }}
          />
          <button
            type="button"
            className="wm-btn wm-btn--compact wm-btn--warn"
            disabled={isBusy}
            onClick={() => onDisableAisle(aisleRow)}
            style={{ flex: 1 }}
          >
            Block aisle
          </button>
          <button
            type="button"
            className="wm-btn wm-btn--compact"
            disabled={isBusy}
            onClick={() => onEnableAisle(aisleRow)}
          >
            Open
          </button>
        </div>
      </ControlSection>

      <ControlSection title="Charging bay faults">
        <div style={{ display: "grid", gridTemplateColumns: "1fr 1fr", gap: "6px" }}>
          <button
            type="button"
            className="wm-btn wm-btn--compact wm-btn--warn"
            disabled={isBusy}
            onClick={onBlockCharger}
          >
            Block charger
          </button>
          <button
            type="button"
            className="wm-btn wm-btn--compact"
            disabled={isBusy}
            onClick={onUnblockChargers}
          >
            Restore all
          </button>
        </div>
      </ControlSection>
    </div>
  );
}

function ControlSection({
  title,
  rightLabel,
  children,
}: {
  title: string;
  rightLabel?: string;
  children: React.ReactNode;
}) {
  return (
    <div
      style={{
        padding: "10px 11px",
        borderRadius: "var(--r-md)",
        background: "var(--p-surface)",
        border: "1px solid var(--line)",
      }}
    >
      <div
        style={{
          display: "flex",
          justifyContent: "space-between",
          alignItems: "baseline",
          marginBottom: "7px",
        }}
      >
        <span style={{ fontSize: "12px", fontWeight: 500, color: "var(--p-ink)" }}>{title}</span>
        {rightLabel && (
          <span className="mono" style={{ fontSize: "11.5px", color: "var(--p-muted)" }}>
            {rightLabel}
          </span>
        )}
      </div>
      {children}
    </div>
  );
}
