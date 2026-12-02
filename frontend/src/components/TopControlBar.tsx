import {
  Bot,
  MousePointer,
  PackagePlus,
  Pause,
  Play,
  RotateCcw,
  ShieldAlert,
  StepForward,
} from "lucide-react";
import type { ConnectionStatus } from "../hooks/useSimulation";
import type { SimulationRunState } from "../types/simulation";

interface TopControlBarProps {
  runState: SimulationRunState;
  timestep: number;
  simTimeSeconds: number;
  speedHz: number;
  activeScenario: string;
  connectionStatus: ConnectionStatus;
  interactionMode: "inspect" | "obstacle" | "spawn";
  isBusy: boolean;
  onStart: () => void;
  onPause: () => void;
  onResume: () => void;
  onStep: () => void;
  onReset: () => void;
  onSpeedChange: (speedHz: number) => void;
  onSpawnRobot: () => void;
  onGenerateOrder: () => void;
  onChangeInteractionMode: (mode: "inspect" | "obstacle" | "spawn") => void;
}

function WarehouseMark() {
  return (
    <svg
      width="24"
      height="24"
      viewBox="0 0 24 24"
      fill="none"
      aria-hidden="true"
      style={{ flexShrink: 0 }}
    >
      <rect
        x="2"
        y="2"
        width="20"
        height="20"
        rx="4"
        stroke="var(--p-ink)"
        strokeWidth="1.6"
      />
      <path d="M2 9.5H22M9.5 2V22" stroke="var(--line-strong)" strokeWidth="1.2" />
      <rect x="12.5" y="12.5" width="6" height="6" rx="1.2" fill="var(--p-accent)" />
      <circle cx="6" cy="6" r="1.4" fill="var(--p-ink)" />
    </svg>
  );
}

export function TopControlBar({
  runState,
  timestep,
  simTimeSeconds,
  speedHz,
  activeScenario,
  connectionStatus,
  interactionMode,
  isBusy,
  onStart,
  onPause,
  onResume,
  onStep,
  onReset,
  onSpeedChange,
  onSpawnRobot,
  onGenerateOrder,
  onChangeInteractionMode,
}: TopControlBarProps) {
  const isRunning = runState === "Running";
  const isPaused = runState === "Paused";

  const wsDotColor =
    connectionStatus === "live"
      ? "var(--ok)"
      : connectionStatus === "connecting"
        ? "var(--warn)"
        : "var(--danger)";

  const runStatusLabel =
    runState === "Running" ? "Running" : runState === "Paused" ? "Paused" : "Standby";

  const runDotColor =
    isRunning ? "var(--ok)" : isPaused ? "var(--warn)" : "var(--p-muted)";

  return (
    <header
      style={{
        display: "flex",
        flexWrap: "wrap",
        alignItems: "center",
        justifyContent: "space-between",
        gap: "12px",
        minHeight: "56px",
        padding: "8px 18px",
        background: "var(--p-panel)",
        borderBottom: "1px solid var(--line)",
        zIndex: 10,
      }}
    >
      {/* Left: Geometric mark, wordmark, live simulation clock & scenario */}
      <div style={{ display: "flex", alignItems: "center", gap: "16px", flexWrap: "wrap" }}>
        <div style={{ display: "flex", alignItems: "center", gap: "9px" }}>
          <WarehouseMark />
          <div style={{ display: "flex", alignItems: "baseline", gap: "7px" }}>
            <span
              style={{
                fontFamily: "var(--font-display)",
                fontWeight: 500,
                fontSize: "15.5px",
                letterSpacing: "-0.025em",
                color: "var(--p-ink)",
              }}
            >
              WarehouseMind
            </span>
            <span style={{ fontSize: "12.5px", color: "var(--p-muted)", fontWeight: 400 }}>
              Digital Twin
            </span>
          </div>
        </div>

        <div
          style={{
            display: "inline-flex",
            alignItems: "center",
            gap: "10px",
            height: "30px",
            padding: "0 10px",
            borderRadius: "var(--r-sm)",
            background: "var(--p-surface)",
            border: "1px solid var(--line)",
            fontSize: "12.5px",
          }}
        >
          <span
            style={{ display: "inline-flex", alignItems: "center", gap: "6px" }}
            title={`WebSocket: ${connectionStatus}`}
          >
            <span
              style={{
                width: 7,
                height: 7,
                borderRadius: "50%",
                backgroundColor: wsDotColor,
              }}
            />
            <span style={{ color: "var(--p-muted)", fontWeight: 500 }}>
              {connectionStatus === "live"
                ? "Live"
                : connectionStatus === "connecting"
                  ? "Connecting"
                  : "Offline"}
            </span>
          </span>

          <span style={{ color: "var(--line-strong)" }}>|</span>

          <span style={{ display: "inline-flex", alignItems: "center", gap: "6px" }}>
            <span
              style={{
                width: 7,
                height: 7,
                borderRadius: "50%",
                backgroundColor: runDotColor,
              }}
            />
            <span style={{ color: "var(--p-ink)", fontWeight: 500 }}>{runStatusLabel}</span>
          </span>

          <span style={{ color: "var(--line-strong)" }}>|</span>

          <span className="mono" style={{ color: "var(--p-ink)", fontSize: "12px" }}>
            T={timestep} · {simTimeSeconds.toFixed(1)}s
          </span>
        </div>

        {activeScenario && (
          <span
            style={{
              fontSize: "12.5px",
              color: "var(--p-muted)",
            }}
          >
            Layout:{" "}
            <strong style={{ fontWeight: 500, color: "var(--p-ink)" }}>{activeScenario}</strong>
          </span>
        )}
      </div>

      {/* Right: Primary simulation execution, speed, dispatch & click mode */}
      <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: "7px" }}>
        {!isRunning ? (
          <button
            type="button"
            className="wm-btn wm-btn--primary"
            onClick={isPaused ? onResume : onStart}
            disabled={isBusy}
          >
            <Play size={13} />
            <span>{isPaused ? "Resume" : "Start"}</span>
          </button>
        ) : (
          <button
            type="button"
            className="wm-btn wm-btn--ink"
            onClick={onPause}
            disabled={isBusy}
          >
            <Pause size={13} />
            <span>Pause</span>
          </button>
        )}

        <button
          type="button"
          className="wm-btn"
          onClick={onStep}
          disabled={isBusy || isRunning}
          title="Advance 1 deterministic timestep"
        >
          <StepForward size={13} />
          <span>Step</span>
        </button>

        <button type="button" className="wm-btn" onClick={onReset} disabled={isBusy}>
          <RotateCcw size={13} />
          <span>Reset</span>
        </button>

        <div
          style={{
            display: "inline-flex",
            alignItems: "center",
            gap: "7px",
            height: "32px",
            padding: "0 10px",
            borderRadius: "var(--r-sm)",
            background: "var(--p-surface)",
            border: "1px solid var(--line)",
            fontSize: "12px",
          }}
        >
          <span style={{ color: "var(--p-muted)", fontWeight: 500 }}>Rate</span>
          <input
            type="range"
            min={1}
            max={25}
            step={1}
            value={Math.round(speedHz)}
            onChange={(e) => onSpeedChange(Number(e.target.value))}
            aria-label="Simulation speed in Hz"
            style={{ width: 68, accentColor: "var(--p-accent)", cursor: "pointer" }}
          />
          <span className="mono" style={{ minWidth: 34, textAlign: "right", fontWeight: 500 }}>
            {speedHz.toFixed(0)}Hz
          </span>
        </div>

        <div style={{ width: 1, height: 20, background: "var(--line)" }} />

        <button type="button" className="wm-btn" onClick={onSpawnRobot} disabled={isBusy}>
          <Bot size={13} />
          <span>Spawn AMR</span>
        </button>

        <button type="button" className="wm-btn" onClick={onGenerateOrder} disabled={isBusy}>
          <PackagePlus size={13} />
          <span>New Order</span>
        </button>

        <div className="wm-seg" role="group" aria-label="Floor click mode">
          <button
            type="button"
            className="wm-seg__item"
            data-active={interactionMode === "inspect"}
            onClick={() => onChangeInteractionMode("inspect")}
            title="Inspect robots and warehouse bays"
          >
            <MousePointer size={12} />
            <span>Inspect</span>
          </button>
          <button
            type="button"
            className="wm-seg__item"
            data-active={interactionMode === "obstacle"}
            onClick={() => onChangeInteractionMode("obstacle")}
            title="Click floor cells to place or clear obstacles"
          >
            <ShieldAlert size={12} />
            <span>Obstacle</span>
          </button>
        </div>
      </div>
    </header>
  );
}
