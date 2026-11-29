import { useState } from "react";
import { TopControlBar } from "./components/TopControlBar";
import { TelemetrySidebar } from "./components/dashboard/TelemetrySidebar";
import { WarehouseScene } from "./components/scene/WarehouseScene";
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

  const [showAllPaths, setShowAllPaths] = useState(false);
  const [showGrid, setShowGrid] = useState(true);
  const [cameraResetToken, setCameraResetToken] = useState(0);
  const [interactionMode, setInteractionMode] = useState<"inspect" | "obstacle" | "spawn">(
    "inspect"
  );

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
        connectionStatus={connectionStatus}
        showAllPaths={showAllPaths}
        showGrid={showGrid}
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
        onTogglePaths={() => setShowAllPaths((v) => !v)}
        onToggleGrid={() => setShowGrid((v) => !v)}
        onCameraReset={() => setCameraResetToken((n) => n + 1)}
        onChangeInteractionMode={setInteractionMode}
      />

      {error && (
        <div
          style={{
            display: "flex",
            justifyContent: "space-between",
            alignItems: "center",
            padding: "8px 16px",
            background: "rgba(239, 68, 68, 0.14)",
            borderBottom: "1px solid rgba(239, 68, 68, 0.45)",
            color: "#fca5a5",
            fontSize: "12px",
          }}
        >
          <span>{error}</span>
          <button
            type="button"
            onClick={clearError}
            style={{
              background: "transparent",
              border: "none",
              color: "#fca5a5",
              cursor: "pointer",
              fontWeight: 600,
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
            showAllPaths={showAllPaths}
            showGrid={showGrid}
            cameraResetToken={cameraResetToken}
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
