import { useState } from "react";
import { TopControlBar } from "./components/TopControlBar";
import { TelemetrySidebar } from "./components/dashboard/TelemetrySidebar";
import type { SceneLayers } from "./components/scene/WarehouseEnvironment";
import { WarehouseScene, type CameraPreset } from "./components/scene/WarehouseScene";
import { useSimulation } from "./hooks/useSimulation";

export function App() {
  const {
    state,
    scenarios,
    selectedRobotId,
    setSelectedRobotId,
    connectionStatus,
    error,
    clearError,
    isBusy,
    lastStateUpdatedAtRef,
    actions,
  } = useSimulation();

  const [layers, setLayers] = useState<SceneLayers>({
    grid: true,
    paths: true,
    zones: true,
    shelves: true,
    congestion: true,
    labels: true,
  });
  const [cameraPreset, setCameraPreset] = useState<CameraPreset>("isometric");
  const [cameraCommandToken, setCameraCommandToken] = useState(0);
  const [interactionMode, setInteractionMode] = useState<"inspect" | "obstacle" | "spawn">(
    "inspect"
  );

  const handleToggleLayer = (layer: keyof SceneLayers) => {
    setLayers((prev) => ({ ...prev, [layer]: !prev[layer] }));
  };

  const handleCameraPreset = (preset: CameraPreset) => {
    setCameraPreset(preset);
    setCameraCommandToken((n) => n + 1);
  };

  const handleCameraReset = () => {
    setCameraPreset("isometric");
    setCameraCommandToken((n) => n + 1);
  };

  const handleCellClick = (x: number, y: number, cellChar: string) => {
    if (interactionMode === "obstacle") {
      void actions.toggleObstacle({ x, y }, cellChar === "X");
    } else if (interactionMode === "spawn") {
      void actions.spawnRobot({ x, y });
    }
  };

  return (
    <div
      style={{
        display: "flex",
        flexDirection: "column",
        width: "100vw",
        height: "100vh",
        overflow: "hidden",
        background: "var(--bg-canvas)",
      }}
    >
      <TopControlBar
        runState={state?.run_state ?? "Idle"}
        timestep={state?.timestep ?? 0}
        simTimeSeconds={state?.simulation_time_seconds ?? 0}
        speedHz={state?.speed_hz ?? 4}
        activeScenario={state?.active_scenario ?? ""}
        connectionStatus={connectionStatus}
        layers={layers}
        cameraPreset={cameraPreset}
        interactionMode={interactionMode}
        isBusy={isBusy}
        onStart={() => void actions.start()}
        onPause={() => void actions.pause()}
        onResume={() => void actions.resume()}
        onStep={() => void actions.step(1)}
        onReset={() => void actions.reset()}
        onSpeedChange={(hz) => void actions.setSpeed(hz)}
        onSpawnRobot={() => void actions.spawnRobot()}
        onGenerateOrder={() => void actions.generateOrders(1)}
        onToggleLayer={handleToggleLayer}
        onCameraReset={handleCameraReset}
        onCameraPreset={handleCameraPreset}
        onChangeInteractionMode={setInteractionMode}
      />

      {error && (
        <div
          style={{
            display: "flex",
            justifyContent: "space-between",
            alignItems: "center",
            padding: "8px 18px",
            background: "#FEF2F2",
            borderBottom: "1px solid #FECACA",
            color: "#DC2626",
            fontSize: "12px",
            fontWeight: 500,
          }}
        >
          <span>{error}</span>
          <button
            type="button"
            onClick={clearError}
            style={{
              background: "transparent",
              border: "none",
              color: "#DC2626",
              cursor: "pointer",
              fontWeight: 700,
            }}
          >
            Dismiss
          </button>
        </div>
      )}

      <main className="app-main-grid">
        <div style={{ minWidth: 0, minHeight: 0 }}>
          <WarehouseScene
            state={state}
            selectedRobotId={selectedRobotId}
            layers={layers}
            cameraPreset={cameraPreset}
            cameraCommandToken={cameraCommandToken}
            interactionMode={interactionMode}
            lastStateUpdatedAtRef={lastStateUpdatedAtRef}
            onSelectRobot={setSelectedRobotId}
            onCellClick={handleCellClick}
          />
        </div>

        <TelemetrySidebar
          state={state}
          scenarios={scenarios}
          selectedRobotId={selectedRobotId}
          isBusy={isBusy}
          onSelectRobot={setSelectedRobotId}
          onToggleRobotAvailability={(id, avail) =>
            void actions.toggleRobotAvailability(id, avail)
          }
          onLoadScenario={(name) => void actions.loadScenario(name)}
          onSpawnObstacles={(cnt) => void actions.spawnRandomObstacles(cnt)}
          onClearObstacles={() => void actions.clearObstacles()}
          onDisableAisle={(row) => void actions.disableAisle(row)}
          onEnableAisle={(row) => void actions.enableAisle(row)}
          onSetFleetSpeed={(spd) => void actions.setFleetSpeed(spd)}
          onSetFleetSize={(cnt) => void actions.setFleetSize(cnt)}
          onSetArrivalRate={(rate) => void actions.setOrderArrivalRate(rate)}
          onBlockCharger={() => void actions.blockChargingStation()}
          onUnblockChargers={() => void actions.unblockChargingStations()}
          onSpawnEmergencyOrder={() => void actions.spawnEmergencyOrder()}
        />
      </main>
    </div>
  );
}

export default App;
