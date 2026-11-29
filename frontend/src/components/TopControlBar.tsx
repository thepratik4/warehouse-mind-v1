import {
  Bot,
  Camera,
  Grid,
  Layers,
  PackagePlus,
  Pause,
  Play,
  RotateCcw,
  Route,
  StepForward,
} from "lucide-react";
import type { ConnectionStatus } from "../hooks/useSimulation";
import type { SimulationRunState } from "../types/simulation";

interface TopControlBarProps {
  runState: SimulationRunState;
  timestep: number;
  simTimeSeconds: number;
  speedHz: number;
  connectionStatus: ConnectionStatus;
  showAllPaths: boolean;
  showGrid: boolean;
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
  onTogglePaths: () => void;
  onToggleGrid: () => void;
  onCameraReset: () => void;
  onChangeInteractionMode: (mode: "inspect" | "obstacle" | "spawn") => void;
}

export function TopControlBar({
  runState,
  timestep,
  simTimeSeconds,
  speedHz,
  connectionStatus,
  showAllPaths,
  showGrid,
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
  onTogglePaths,
  onToggleGrid,
  onCameraReset,
  onChangeInteractionMode,
}: TopControlBarProps) {
  const isRunning = runState === "Running";
  const isPaused = runState === "Paused";

  const wsBadgeColor =
    connectionStatus === "live"
      ? "#10b981"
      : connectionStatus === "connecting"
        ? "#f59e0b"
        : "#ef4444";

  return (
    <header
      style={{
        display: "flex",
        flexWrap: "wrap",
        alignItems: "center",
        justifyContent: "space-between",
        gap: "12px",
        padding: "10px 16px",
        background: "var(--bg-panel)",
        borderBottom: "1px solid var(--border-subtle)",
      }}
    >
      {/* Left: Brand & live telemetry clock */}
      <div style={{ display: "flex", alignItems: "center", gap: "14px" }}>
        <div style={{ display: "flex", alignItems: "center", gap: "8px" }}>
          <div
            style={{
              width: 10,
              height: 10,
              borderRadius: 2,
              background: "var(--accent-cyan)",
              boxShadow: "0 0 10px rgba(34, 211, 238, 0.7)",
            }}
          />
          <span style={{ fontWeight: 700, fontSize: "14px", letterSpacing: "0.06em" }}>
            WAREHOUSEMIND
          </span>
          <span
            style={{
              fontSize: "11px",
              color: "var(--text-muted)",
              borderLeft: "1px solid var(--border-subtle)",
              paddingLeft: "8px",
            }}
          >
            3D DIGITAL TWIN
          </span>
        </div>

        <div
          style={{
            display: "flex",
            alignItems: "center",
            gap: "10px",
            padding: "4px 10px",
            borderRadius: "6px",
            background: "var(--bg-elevated)",
            border: "1px solid var(--border-subtle)",
            fontSize: "12px",
          }}
        >
          <span style={{ display: "inline-flex", alignItems: "center", gap: 6 }}>
            <span
              style={{
                width: 7,
                height: 7,
                borderRadius: "50%",
                backgroundColor: wsBadgeColor,
              }}
            />
            <span style={{ color: "var(--text-secondary)", textTransform: "uppercase", fontSize: "10px" }}>
              {connectionStatus}
            </span>
          </span>
          <span style={{ color: "var(--border-strong)" }}>|</span>
          <span className="mono" style={{ color: "var(--text-primary)" }}>
            T={timestep} ({simTimeSeconds.toFixed(1)}s)
          </span>
          <span
            style={{
              fontSize: "10px",
              fontWeight: 600,
              padding: "2px 6px",
              borderRadius: "4px",
              background: isRunning
                ? "rgba(16, 185, 129, 0.16)"
                : isPaused
                  ? "rgba(245, 158, 11, 0.16)"
                  : "rgba(148, 163, 184, 0.14)",
              color: isRunning
                ? "#34d399"
                : isPaused
                  ? "#fbbf24"
                  : "#94a3b8",
            }}
          >
            {runState.toUpperCase()}
          </span>
        </div>
      </div>

      {/* Center & Right: Simulation controls */}
      <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: "8px" }}>
        {!isRunning ? (
          <ControlButton
            accent="emerald"
            icon={<Play size={14} />}
            label={isPaused ? "Resume" : "Start"}
            onClick={isPaused ? onResume : onStart}
            disabled={isBusy}
          />
        ) : (
          <ControlButton
            accent="amber"
            icon={<Pause size={14} />}
            label="Pause"
            onClick={onPause}
            disabled={isBusy}
          />
        )}

        <ControlButton
          icon={<StepForward size={14} />}
          label="Step"
          onClick={onStep}
          disabled={isBusy || isRunning}
          title="Advance 1 simulation timestep"
        />

        <ControlButton
          icon={<RotateCcw size={14} />}
          label="Reset"
          onClick={onReset}
          disabled={isBusy}
        />

        {/* Simulation speed control */}
        <div
          style={{
            display: "flex",
            alignItems: "center",
            gap: "8px",
            padding: "5px 10px",
            borderRadius: "6px",
            background: "var(--bg-elevated)",
            border: "1px solid var(--border-subtle)",
            fontSize: "12px",
          }}
        >
          <span style={{ color: "var(--text-secondary)", fontSize: "11px" }}>Speed</span>
          <input
            type="range"
            min={1}
            max={25}
            step={1}
            value={Math.round(speedHz)}
            onChange={(e) => onSpeedChange(Number(e.target.value))}
            style={{ width: 76, accentColor: "#22d3ee", cursor: "pointer" }}
          />
          <span className="mono" style={{ minWidth: 38, textAlign: "right", color: "#22d3ee" }}>
            {speedHz.toFixed(0)}Hz
          </span>
        </div>

        <Divider />

        <ControlButton
          accent="cyan"
          icon={<Bot size={14} />}
          label="Spawn Robot"
          onClick={onSpawnRobot}
          disabled={isBusy}
        />

        <ControlButton
          accent="cyan"
          icon={<PackagePlus size={14} />}
          label="Generate Order"
          onClick={onGenerateOrder}
          disabled={isBusy}
        />

        <Divider />

        <ControlButton
          active={showAllPaths}
          icon={<Route size={14} />}
          label="Paths"
          onClick={onTogglePaths}
          title="Toggle planned routes for all robots"
        />

        <ControlButton
          active={showGrid}
          icon={<Grid size={14} />}
          label="Grid"
          onClick={onToggleGrid}
          title="Toggle warehouse floor grid"
        />

        <ControlButton
          active={interactionMode === "obstacle"}
          icon={<Layers size={14} />}
          label={interactionMode === "obstacle" ? "Obstacle Click: ON" : "Obstacle Mode"}
          onClick={() =>
            onChangeInteractionMode(interactionMode === "obstacle" ? "inspect" : "obstacle")
          }
          title="Click floor cells in 3D to place/remove dynamic temporary obstacles"
        />

        <ControlButton
          icon={<Camera size={14} />}
          label="Reset Camera"
          onClick={onCameraReset}
        />
      </div>
    </header>
  );
}

function Divider() {
  return (
    <div
      style={{
        width: 1,
        height: 22,
        background: "var(--border-subtle)",
        margin: "0 2px",
      }}
    />
  );
}

interface ControlButtonProps {
  icon: React.ReactNode;
  label: string;
  onClick: () => void;
  disabled?: boolean;
  active?: boolean;
  accent?: "cyan" | "emerald" | "amber";
  title?: string;
}

function ControlButton({
  icon,
  label,
  onClick,
  disabled,
  active,
  accent,
  title,
}: ControlButtonProps) {
  let borderColor = "var(--border-subtle)";
  let bg = "var(--bg-elevated)";
  let color = "var(--text-primary)";

  if (accent === "emerald") {
    bg = "rgba(16, 185, 129, 0.16)";
    borderColor = "rgba(16, 185, 129, 0.45)";
    color = "#34d399";
  } else if (accent === "amber") {
    bg = "rgba(245, 158, 11, 0.16)";
    borderColor = "rgba(245, 158, 11, 0.45)";
    color = "#fbbf24";
  } else if (accent === "cyan") {
    bg = "rgba(34, 211, 238, 0.12)";
    borderColor = "rgba(34, 211, 238, 0.36)";
    color = "#67e8f9";
  } else if (active) {
    bg = "rgba(34, 211, 238, 0.16)";
    borderColor = "rgba(34, 211, 238, 0.55)";
    color = "#22d3ee";
  }

  return (
    <button
      type="button"
      title={title}
      disabled={disabled}
      onClick={onClick}
      style={{
        display: "inline-flex",
        alignItems: "center",
        gap: "6px",
        padding: "6px 10px",
        borderRadius: "6px",
        border: `1px solid ${borderColor}`,
        background: bg,
        color,
        fontSize: "12px",
        fontWeight: 500,
        cursor: disabled ? "not-allowed" : "pointer",
        opacity: disabled ? 0.55 : 1,
        transition: "background 0.15s ease, border-color 0.15s ease",
      }}
    >
      {icon}
      <span>{label}</span>
    </button>
  );
}
