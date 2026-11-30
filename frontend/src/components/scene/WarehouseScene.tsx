import { ContactShadows, OrbitControls } from "@react-three/drei";
import { Canvas } from "@react-three/fiber";
import { useEffect, useMemo, useRef } from "react";
import * as THREE from "three";
import type { OrbitControls as OrbitControlsImpl } from "three-stdlib";
import type { SimulationState } from "../../types/simulation";
import { RobotFleet } from "./RobotFleet";
import { WarehouseEnvironment, type SceneLayers } from "./WarehouseEnvironment";

export type CameraPreset = "isometric" | "topdown";

interface WarehouseSceneProps {
  state: SimulationState | null;
  selectedRobotId: number | null;
  layers: SceneLayers;
  cameraPreset: CameraPreset;
  cameraCommandToken: number;
  interactionMode: "inspect" | "obstacle" | "spawn";
  lastStateUpdatedAtRef: React.MutableRefObject<number>;
  onSelectRobot: (robotId: number | null) => void;
  onCellClick: (x: number, y: number, cellChar: string) => void;
}

export function WarehouseScene({
  state,
  selectedRobotId,
  layers,
  cameraPreset,
  cameraCommandToken,
  interactionMode,
  lastStateUpdatedAtRef,
  onSelectRobot,
  onCellClick,
}: WarehouseSceneProps) {
  const controlsRef = useRef<OrbitControlsImpl | null>(null);

  // Frame elevated isometric default dynamically so the warehouse occupies ~75-85% of viewport
  const cameraCoords = useMemo(() => {
    const w = state?.warehouse.width ?? 24;
    const h = state?.warehouse.height ?? 16;
    const span = Math.max(w, h);
    const isoPos: [number, number, number] = [span * 0.72, span * 0.74, span * 0.84];
    const topPos: [number, number, number] = [0, span * 1.15, 0.01];
    return { isoPos, topPos, maxDist: span * 3.2 };
  }, [state?.warehouse.height, state?.warehouse.width]);

  useEffect(() => {
    const controls = controlsRef.current;
    if (!controls) return;
    const targetPos = cameraPreset === "topdown" ? cameraCoords.topPos : cameraCoords.isoPos;
    controls.object.position.set(targetPos[0], targetPos[1], targetPos[2]);
    controls.target.set(0, 0, 0);
    controls.update();
  }, [cameraCommandToken, cameraCoords, cameraPreset]);

  return (
    <div style={{ position: "relative", width: "100%", height: "100%", background: "#E9EEF5" }}>
      <Canvas
        shadows
        dpr={[1, 2]}
        gl={{ antialias: true, toneMapping: THREE.ACESFilmicToneMapping, toneMappingExposure: 1.04 }}
        camera={{ position: cameraCoords.isoPos, fov: 40, near: 0.1, far: 280 }}
        onPointerMissed={() => onSelectRobot(null)}
      >
        <color attach="background" args={["#E9EEF5"]} />
        <fog attach="fog" args={["#E9EEF5", 58, 145]} />

        {/* Bright balanced multi-point industrial facility lighting */}
        <ambientLight intensity={0.78} color="#ffffff" />
        <hemisphereLight args={["#ffffff", "#cbd5e1", 0.7]} />
        <directionalLight
          position={[20, 34, 22]}
          intensity={1.35}
          color="#fffdf8"
          castShadow
          shadow-mapSize-width={2048}
          shadow-mapSize-height={2048}
          shadow-bias={-0.0004}
          shadow-camera-left={-26}
          shadow-camera-right={26}
          shadow-camera-top={26}
          shadow-camera-bottom={-26}
        />
        <directionalLight position={[-18, 20, -16]} intensity={0.42} color="#dbeafe" />

        <ContactShadows
          position={[0, 0.002, 0]}
          opacity={0.22}
          scale={56}
          blur={2.2}
          far={6}
          resolution={512}
          color="#1e293b"
        />

        <OrbitControls
          ref={controlsRef}
          makeDefault
          enableDamping
          dampingFactor={0.08}
          minDistance={7}
          maxDistance={cameraCoords.maxDist}
          maxPolarAngle={Math.PI / 2 - 0.04}
        />

        {state && (
          <>
            <WarehouseEnvironment
              warehouse={state.warehouse}
              layers={layers}
              interactionMode={interactionMode}
              onCellClick={onCellClick}
              onBackgroundClick={() => onSelectRobot(null)}
            />
            <RobotFleet
              robots={state.robots}
              orders={state.orders}
              warehouse={state.warehouse}
              speedHz={state.speed_hz}
              lastStateUpdatedAtRef={lastStateUpdatedAtRef}
              selectedRobotId={selectedRobotId}
              showAllPaths={layers.paths}
              showLabels={layers.labels}
              onSelectRobot={(id) => onSelectRobot(id)}
            />
          </>
        )}
      </Canvas>

      {/* Clean light-enterprise floating viewport legend */}
      <div
        style={{
          position: "absolute",
          left: 14,
          bottom: 14,
          display: "flex",
          flexWrap: "wrap",
          gap: "12px",
          alignItems: "center",
          padding: "8px 13px",
          borderRadius: "8px",
          background: "rgba(255, 255, 255, 0.92)",
          border: "1px solid #E2E8F0",
          boxShadow: "0 4px 16px rgba(24, 34, 48, 0.08)",
          backdropFilter: "blur(8px)",
          fontSize: "11px",
          fontWeight: 500,
          color: "#475569",
          pointerEvents: "none",
        }}
      >
        <LegendItem color="#16A34A" label="Pickup Zone" />
        <LegendItem color="#2563EB" label="Drop-off / Planned" />
        <LegendItem color="#F59E0B" label="Charging Bay" />
        <LegendItem color="#DC2626" label="Obstacle / Blocked" />
        <span style={{ color: "#CBD5E1" }}>|</span>
        <span style={{ color: "#64748B" }}>Drag: Orbit · Right-Drag: Pan · Scroll: Zoom · Click AMR: Inspect</span>
      </div>
    </div>
  );
}

function LegendItem({ color, label }: { color: string; label: string }) {
  return (
    <span style={{ display: "inline-flex", alignItems: "center", gap: 6 }}>
      <span
        style={{
          width: 9,
          height: 9,
          borderRadius: 2,
          backgroundColor: color,
          display: "inline-block",
        }}
      />
      <span>{label}</span>
    </span>
  );
}
