import { OrbitControls } from "@react-three/drei";
import { Canvas } from "@react-three/fiber";
import { useEffect, useRef } from "react";
import type { OrbitControls as OrbitControlsImpl } from "three-stdlib";
import type { SimulationState } from "../../types/simulation";
import { RobotFleet } from "./RobotFleet";
import { WarehouseEnvironment } from "./WarehouseEnvironment";

interface WarehouseSceneProps {
  state: SimulationState | null;
  selectedRobotId: number | null;
  showAllPaths: boolean;
  showGrid: boolean;
  cameraResetToken: number;
  interactionMode: "inspect" | "obstacle" | "spawn";
  lastStateUpdatedAtRef: React.MutableRefObject<number>;
  onSelectRobot: (robotId: number | null) => void;
  onCellClick: (x: number, y: number, cellChar: string) => void;
}

export function WarehouseScene({
  state,
  selectedRobotId,
  showAllPaths,
  showGrid,
  cameraResetToken,
  interactionMode,
  lastStateUpdatedAtRef,
  onSelectRobot,
  onCellClick,
}: WarehouseSceneProps) {
  const controlsRef = useRef<OrbitControlsImpl | null>(null);

  useEffect(() => {
    const controls = controlsRef.current;
    if (!controls) return;
    controls.object.position.set(22, 24, 26);
    controls.target.set(0, 0, 0);
    controls.update();
  }, [cameraResetToken]);

  return (
    <div style={{ position: "relative", width: "100%", height: "100%" }}>
      <Canvas
        shadows
        dpr={[1, 2]}
        camera={{ position: [22, 24, 26], fov: 42, near: 0.1, far: 250 }}
        onPointerMissed={() => onSelectRobot(null)}
      >
        <color attach="background" args={["#090d13"]} />
        <fog attach="fog" args={["#090d13", 45, 110]} />

        <ambientLight intensity={0.45} />
        <hemisphereLight args={["#93c5fd", "#0f172a", 0.5]} />
        <directionalLight
          position={[18, 32, 20]}
          intensity={1.35}
          castShadow
          shadow-mapSize-width={2048}
          shadow-mapSize-height={2048}
          shadow-camera-left={-22}
          shadow-camera-right={22}
          shadow-camera-top={22}
          shadow-camera-bottom={-22}
        />

        <OrbitControls
          ref={controlsRef}
          makeDefault
          enableDamping
          dampingFactor={0.08}
          minDistance={8}
          maxDistance={75}
          maxPolarAngle={Math.PI / 2 - 0.06}
        />

        {state && (
          <>
            <WarehouseEnvironment
              warehouse={state.warehouse}
              showGrid={showGrid}
              interactionMode={interactionMode}
              onCellClick={onCellClick}
              onBackgroundClick={() => onSelectRobot(null)}
            />
            <RobotFleet
              robots={state.robots}
              orders={state.orders}
              width={state.warehouse.width}
              height={state.warehouse.height}
              speedHz={state.speed_hz}
              lastStateUpdatedAtRef={lastStateUpdatedAtRef}
              selectedRobotId={selectedRobotId}
              showAllPaths={showAllPaths}
              onSelectRobot={(id) => onSelectRobot(id)}
            />
          </>
        )}
      </Canvas>

      {/* Subtle 3D viewport legend & interaction hint */}
      <div
        style={{
          position: "absolute",
          left: 14,
          bottom: 14,
          display: "flex",
          flexWrap: "wrap",
          gap: "12px",
          alignItems: "center",
          padding: "7px 12px",
          borderRadius: "8px",
          background: "rgba(16, 22, 32, 0.86)",
          border: "1px solid var(--border-subtle)",
          backdropFilter: "blur(8px)",
          fontSize: "11px",
          color: "var(--text-secondary)",
          pointerEvents: "none",
        }}
      >
        <LegendDot color="#10b981" label="Pickup (P)" />
        <LegendDot color="#22d3ee" label="Drop-off (D)" />
        <LegendDot color="#f59e0b" label="Charger (C)" />
        <LegendDot color="#b45309" label="Racks (S)" />
        <LegendDot color="#ef4444" label="Obstacle (X)" />
        <span style={{ color: "var(--text-muted)" }}>|</span>
        <span>Orbit: Drag · Zoom: Scroll · Select AMR: Click</span>
      </div>
    </div>
  );
}

function LegendDot({ color, label }: { color: string; label: string }) {
  return (
    <span style={{ display: "inline-flex", alignItems: "center", gap: 6 }}>
      <span
        style={{
          width: 8,
          height: 8,
          borderRadius: 2,
          backgroundColor: color,
          display: "inline-block",
        }}
      />
      <span>{label}</span>
    </span>
  );
}
