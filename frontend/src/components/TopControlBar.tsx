import {
  Bot,
  Box,
  Compass,
  Eye,
  Flame,
  Grid,
  Layers,
  MapPin,
  PackagePlus,
  Pause,
  Play,
  RotateCcw,
  Route,
  ShieldAlert,
  StepForward,
  Tag,
} from "lucide-react";
import type { ConnectionStatus } from "../hooks/useSimulation";
import type { SimulationRunState } from "../types/simulation";
import type { CameraPreset } from "./scene/WarehouseScene";
import type { SceneLayers } from "./scene/WarehouseEnvironment";

interface TopControlBarProps {
  runState: SimulationRunState;
  timestep: number;
  simTimeSeconds: number;
  speedHz: number;
  activeScenario: string;
  connectionStatus: ConnectionStatus;
  layers: SceneLayers;
  cameraPreset: CameraPreset;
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
  onToggleLayer: (layer: keyof SceneLayers) => void;
  onCameraReset: () => void;
  onCameraPreset: (preset: CameraPreset) => void;
  onChangeInteractionMode: (mode: "inspect" | "obstacle" | "spawn") => void;
}

export function TopControlBar({
  runState,
  timestep,
  simTimeSeconds,
  speedHz,
  activeScenario,
  connectionStatus,
  layers,
  cameraPreset,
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
  onToggleLayer,
  onCameraReset,
  onCameraPreset,
  onChangeInteractionMode,
}: TopControlBarProps) {
  const isRunning = runState === "Running";
  const isPaused = runState === "Paused";

  const wsBadgeColor =
    connectionStatus === "live"
      ? "var(--accent-success)"
      : connectionStatus === "connecting"
        ? "var(--accent-warning)"
        : "var(--accent-danger)";

  const runStatusStyle = isRunning
    ? { bg: "#DCFCE7", color: "#15803D", border: "#BBF7D0" }
    : isPaused
      ? { bg: "#FEF3C7", color: "#B45309", border: "#FDE68A" }
      : { bg: "#F1F5F9", color: "#475569", border: "#E2E8F0" };

  return (
    <header
      style={{
        display: "flex",
        flexDirection: "column",
        background: "var(--bg-panel)",
        borderBottom: "1px solid var(--border-subtle)",
        boxShadow: "var(--shadow-sm)",
        zIndex: 10,
      }}
    >
      {/* Top Row: Brand, Status, Clock, Scenario */}
      <div
        style={{
          display: "flex",
          flexWrap: "wrap",
          alignItems: "center",
          justifyContent: "space-between",
          gap: "12px",
          padding: "9px 18px",
          borderBottom: "1px solid var(--border-subtle)",
        }}
      >
        <div style={{ display: "flex", alignItems: "center", gap: "14px", flexWrap: "wrap" }}>
          <div style={{ display: "flex", alignItems: "center", gap: "9px" }}>
            <div
              style={{
                width: 28,
                height: 28,
                borderRadius: "7px",
                background: "var(--accent-primary)",
                color: "#FFFFFF",
                display: "flex",
                alignItems: "center",
                justifyContent: "center",
                fontWeight: 800,
                fontSize: "13px",
                letterSpacing: "-0.02em",
              }}
            >
              WM
            </div>
            <div>
              <div style={{ display: "flex", alignItems: "center", gap: "8px" }}>
                <span style={{ fontWeight: 700, fontSize: "14px", color: "var(--text-primary)" }}>
                  WarehouseMind
                </span>
                <span
                  style={{
                    fontSize: "11px",
                    fontWeight: 600,
                    color: "var(--text-muted)",
                    padding: "1px 7px",
                    borderRadius: "999px",
                    background: "var(--bg-elevated)",
                    border: "1px solid var(--border-subtle)",
                  }}
                >
                  3D Digital Twin
                </span>
              </div>
            </div>
          </div>

          <div
            style={{
              display: "flex",
              alignItems: "center",
              gap: "10px",
              padding: "4px 10px",
              borderRadius: "7px",
              background: "var(--bg-subtle)",
              border: "1px solid var(--border-subtle)",
              fontSize: "12px",
            }}
          >
            <span style={{ display: "inline-flex", alignItems: "center", gap: 6 }}>
              <span
                style={{
                  width: 8,
                  height: 8,
                  borderRadius: "50%",
                  backgroundColor: wsBadgeColor,
                }}
              />
              <span
                style={{
                  color: "var(--text-muted)",
                  textTransform: "uppercase",
                  fontSize: "10.5px",
                  fontWeight: 600,
                }}
              >
                {connectionStatus}
              </span>
            </span>

            <span style={{ color: "var(--border-strong)" }}>|</span>

            <span
              style={{
                fontSize: "10.5px",
                fontWeight: 700,
                padding: "2px 8px",
                borderRadius: "999px",
                background: runStatusStyle.bg,
                color: runStatusStyle.color,
                border: `1px solid ${runStatusStyle.border}`,
              }}
            >
              {runState.toUpperCase()}
            </span>

            <span style={{ color: "var(--border-strong)" }}>|</span>

            <span className="mono" style={{ color: "var(--text-primary)", fontWeight: 600 }}>
              T={timestep} ({simTimeSeconds.toFixed(1)}s)
            </span>
          </div>
        </div>

        <div style={{ display: "flex", alignItems: "center", gap: "8px", fontSize: "12px" }}>
          <span style={{ color: "var(--text-muted)", fontWeight: 500 }}>Scenario:</span>
          <span
            style={{
              padding: "4px 10px",
              borderRadius: "6px",
              background: "#EFF6FF",
              border: "1px solid #BFDBFE",
              color: "#1D4ED8",
              fontWeight: 600,
              fontSize: "11.5px",
            }}
          >
            {activeScenario || "Default Fulfillment"}
          </span>
        </div>
      </div>

      {/* Bottom Toolbar Row: Sim Controls, Dispatch, Viewport Layers & Camera Presets */}
      <div
        style={{
          display: "flex",
          flexWrap: "wrap",
          alignItems: "center",
          justifyContent: "space-between",
          gap: "8px",
          padding: "8px 18px",
          background: "var(--bg-subtle)",
        }}
      >
        {/* Playback & Speed & Dispatch */}
        <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: "6px" }}>
          {!isRunning ? (
            <ToolbarButton
              tone="primary"
              icon={<Play size={14} />}
              label={isPaused ? "Resume" : "Start"}
              onClick={isPaused ? onResume : onStart}
              disabled={isBusy}
            />
          ) : (
            <ToolbarButton
              tone="warning"
              icon={<Pause size={14} />}
              label="Pause"
              onClick={onPause}
              disabled={isBusy}
            />
          )}

          <ToolbarButton
            icon={<StepForward size={14} />}
            label="Step"
            onClick={onStep}
            disabled={isBusy || isRunning}
            title="Advance 1 deterministic timestep"
          />

          <ToolbarButton
            icon={<RotateCcw size={14} />}
            label="Reset"
            onClick={onReset}
            disabled={isBusy}
          />

          <div
            style={{
              display: "flex",
              alignItems: "center",
              gap: "8px",
              padding: "4px 10px",
              borderRadius: "7px",
              background: "var(--bg-panel)",
              border: "1px solid var(--border-subtle)",
              fontSize: "12px",
            }}
          >
            <span style={{ color: "var(--text-muted)", fontSize: "11px", fontWeight: 600 }}>
              Speed
            </span>
            <input
              type="range"
              min={1}
              max={25}
              step={1}
              value={Math.round(speedHz)}
              onChange={(e) => onSpeedChange(Number(e.target.value))}
              style={{ width: 72, accentColor: "#2563EB", cursor: "pointer" }}
            />
            <span
              className="mono"
              style={{ minWidth: 36, textAlign: "right", color: "#2563EB", fontWeight: 700 }}
            >
              {speedHz.toFixed(0)}Hz
            </span>
          </div>

          <ToolbarDivider />

          <ToolbarButton
            tone="subtle-blue"
            icon={<Bot size={14} />}
            label="Spawn Robot"
            onClick={onSpawnRobot}
            disabled={isBusy}
          />

          <ToolbarButton
            tone="subtle-green"
            icon={<PackagePlus size={14} />}
            label="Generate Order"
            onClick={onGenerateOrder}
            disabled={isBusy}
          />

          <ToolbarButton
            active={interactionMode === "obstacle"}
            tone={interactionMode === "obstacle" ? "warning" : undefined}
            icon={<ShieldAlert size={14} />}
            label={interactionMode === "obstacle" ? "Add Obstacle: ON" : "Add Obstacle"}
            onClick={() =>
              onChangeInteractionMode(interactionMode === "obstacle" ? "inspect" : "obstacle")
            }
            title="Click warehouse floor cells to place or remove dynamic obstacles"
          />
        </div>

        {/* Camera Presets & Visualization Layers */}
        <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: "6px" }}>
          <span style={{ fontSize: "11px", fontWeight: 600, color: "var(--text-muted)" }}>
            Layers:
          </span>

          <ToolbarButton
            active={layers.paths}
            icon={<Route size={13} />}
            label="Paths"
            onClick={() => onToggleLayer("paths")}
            title="Toggle planned & active AMR routes"
          />
          <ToolbarButton
            active={layers.grid}
            icon={<Grid size={13} />}
            label="Grid"
            onClick={() => onToggleLayer("grid")}
            title="Toggle warehouse floor grid"
          />
          <ToolbarButton
            active={layers.zones}
            icon={<MapPin size={13} />}
            label="Zones"
            onClick={() => onToggleLayer("zones")}
            title="Toggle pickup, drop-off, and charging bay zones"
          />
          <ToolbarButton
            active={layers.shelves}
            icon={<Box size={13} />}
            label="Racks"
            onClick={() => onToggleLayer("shelves")}
            title="Toggle 3D pallet racking bays"
          />
          <ToolbarButton
            active={layers.congestion}
            icon={<Flame size={13} />}
            label="Traffic"
            onClick={() => onToggleLayer("congestion")}
            title="Toggle congestion hotspot overlays"
          />
          <ToolbarButton
            active={layers.labels}
            icon={<Tag size={13} />}
            label="IDs"
            onClick={() => onToggleLayer("labels")}
            title="Toggle floating AMR labels"
          />

          <ToolbarDivider />

          <ToolbarButton
            active={cameraPreset === "isometric"}
            icon={<Compass size={13} />}
            label="Isometric"
            onClick={() => onCameraPreset("isometric")}
            title="Switch to elevated 3/4 isometric camera"
          />
          <ToolbarButton
            active={cameraPreset === "topdown"}
            icon={<Layers size={13} />}
            label="Top-Down"
            onClick={() => onCameraPreset("topdown")}
            title="Switch to overhead floorplan camera"
          />
          <ToolbarButton
            icon={<Eye size={13} />}
            label="Reset Camera"
            onClick={onCameraReset}
          />
        </div>
      </div>
    </header>
  );
}

function ToolbarDivider() {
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

interface ToolbarButtonProps {
  icon: React.ReactNode;
  label: string;
  onClick: () => void;
  disabled?: boolean;
  active?: boolean;
  tone?: "primary" | "warning" | "subtle-blue" | "subtle-green";
  title?: string;
}

function ToolbarButton({
  icon,
  label,
  onClick,
  disabled,
  active,
  tone,
  title,
}: ToolbarButtonProps) {
  let bg = "#FFFFFF";
  let border = "var(--border-subtle)";
  let color = "var(--text-primary)";

  if (tone === "primary") {
    bg = "#2563EB";
    border = "#1D4ED8";
    color = "#FFFFFF";
  } else if (tone === "warning") {
    bg = "#FEF3C7";
    border = "#F59E0B";
    color = "#B45309";
  } else if (tone === "subtle-blue") {
    bg = "#EFF6FF";
    border = "#BFDBFE";
    color = "#1D4ED8";
  } else if (tone === "subtle-green") {
    bg = "#F0FDF4";
    border = "#BBF7D0";
    color = "#15803D";
  } else if (active) {
    bg = "#EFF6FF";
    border = "#93C5FD";
    color = "#1D4ED8";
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
        gap: "5px",
        padding: "5px 10px",
        borderRadius: "7px",
        border: `1px solid ${border}`,
        background: bg,
        color,
        fontSize: "12px",
        fontWeight: 600,
        cursor: disabled ? "not-allowed" : "pointer",
        opacity: disabled ? 0.52 : 1,
        boxShadow: "0 1px 1px rgba(24, 34, 48, 0.04)",
        transition: "background 0.15s ease, border-color 0.15s ease",
        whiteSpace: "nowrap",
      }}
    >
      {icon}
      <span>{label}</span>
    </button>
  );
}
