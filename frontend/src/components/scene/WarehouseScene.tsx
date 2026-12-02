import { ContactShadows, OrbitControls } from "@react-three/drei";
import { Canvas } from "@react-three/fiber";
import {
  Box,
  Compass,
  Eye,
  Flame,
  Grid,
  Layers,
  MapPin,
  Route,
  SlidersHorizontal,
  Tag,
} from "lucide-react";
import { useEffect, useMemo, useRef, useState } from "react";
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
  onToggleLayer: (layer: keyof SceneLayers) => void;
  onCameraPreset: (preset: CameraPreset) => void;
  onCameraReset: () => void;
}

const LAYER_OPTIONS: {
  key: keyof SceneLayers;
  label: string;
  icon: React.ReactNode;
}[] = [
  { key: "paths", label: "Paths", icon: <Route size={13} /> },
  { key: "grid", label: "Grid", icon: <Grid size={13} /> },
  { key: "zones", label: "Zones", icon: <MapPin size={13} /> },
  { key: "shelves", label: "Racks", icon: <Box size={13} /> },
  { key: "congestion", label: "Traffic", icon: <Flame size={13} /> },
  { key: "labels", label: "IDs", icon: <Tag size={13} /> },
];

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
  onToggleLayer,
  onCameraPreset,
  onCameraReset,
}: WarehouseSceneProps) {
  const controlsRef = useRef<OrbitControlsImpl | null>(null);
  const [layersOpen, setLayersOpen] = useState(false);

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
    <div style={{ position: "relative", width: "100%", height: "100%", background: "#EBF0F2" }}>
      <Canvas
        shadows
        dpr={[1, 2]}
        gl={{ antialias: true, toneMapping: THREE.ACESFilmicToneMapping, toneMappingExposure: 1.03 }}
        camera={{ position: cameraCoords.isoPos, fov: 40, near: 0.1, far: 280 }}
        onPointerMissed={() => onSelectRobot(null)}
      >
        <color attach="background" args={["#EBF0F2"]} />
        <fog attach="fog" args={["#EBF0F2", 58, 145]} />

        <ambientLight intensity={0.78} color="#ffffff" />
        <hemisphereLight args={["#ffffff", "#cbd5e1", 0.68]} />
        <directionalLight
          position={[20, 34, 22]}
          intensity={1.32}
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
          opacity={0.2}
          scale={56}
          blur={2.2}
          far={6}
          resolution={512}
          color="#1f3038"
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

      {/* Bottom-left: Quiet scene key & navigation hint */}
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
          borderRadius: "var(--r-sm)",
          background: "var(--p-panel)",
          border: "1px solid var(--line-strong)",
          fontSize: "12px",
          color: "var(--p-muted)",
          pointerEvents: "none",
        }}
      >
        <LegendItem color="#15803d" label="Pickup" />
        <LegendItem color="#0d7480" label="Drop-off" />
        <LegendItem color="#b45309" label="Charger" />
        <LegendItem color="#b91c1c" label="Obstacle" />
        <span style={{ color: "var(--line-strong)" }}>|</span>
        <span>Orbit: Drag · Pan: Right-drag · Inspect: Click AMR</span>
      </div>

      {/* Bottom-right: Camera framing & layer controls on the canvas */}
      <div
        style={{
          position: "absolute",
          right: 14,
          bottom: 14,
          display: "flex",
          flexDirection: "column",
          alignItems: "flex-end",
          gap: "8px",
        }}
      >
        {layersOpen && (
          <div
            style={{
              display: "grid",
              gridTemplateColumns: "repeat(3, auto)",
              gap: "6px",
              padding: "8px",
              borderRadius: "var(--r-md)",
              background: "var(--p-panel)",
              border: "1px solid var(--line-strong)",
              boxShadow: "0 8px 24px color-mix(in oklab, var(--p-ink) 12%, transparent)",
            }}
          >
            {LAYER_OPTIONS.map((opt) => (
              <button
                key={opt.key}
                type="button"
                className={`wm-btn wm-btn--compact ${
                  layers[opt.key] ? "wm-btn--active" : ""
                }`}
                onClick={() => onToggleLayer(opt.key)}
              >
                {opt.icon}
                <span>{opt.label}</span>
              </button>
            ))}
          </div>
        )}

        <div
          style={{
            display: "flex",
            alignItems: "center",
            gap: "6px",
            padding: "4px",
            borderRadius: "var(--r-sm)",
            background: "var(--p-panel)",
            border: "1px solid var(--line-strong)",
          }}
        >
          <div className="wm-seg" role="group" aria-label="Camera angle">
            <button
              type="button"
              className="wm-seg__item"
              data-active={cameraPreset === "isometric"}
              onClick={() => onCameraPreset("isometric")}
            >
              <Compass size={12} />
              <span>Isometric</span>
            </button>
            <button
              type="button"
              className="wm-seg__item"
              data-active={cameraPreset === "topdown"}
              onClick={() => onCameraPreset("topdown")}
            >
              <Layers size={12} />
              <span>Top-Down</span>
            </button>
          </div>

          <button
            type="button"
            className="wm-btn wm-btn--compact"
            onClick={onCameraReset}
            title="Reset camera framing"
          >
            <Eye size={12} />
            <span>Reset</span>
          </button>

          <button
            type="button"
            className={`wm-btn wm-btn--compact ${layersOpen ? "wm-btn--active" : ""}`}
            onClick={() => setLayersOpen((open) => !open)}
            aria-expanded={layersOpen}
          >
            <SlidersHorizontal size={12} />
            <span>Layers</span>
          </button>
        </div>
      </div>
    </div>
  );
}

function LegendItem({ color, label }: { color: string; label: string }) {
  return (
    <span style={{ display: "inline-flex", alignItems: "center", gap: 6, fontWeight: 500 }}>
      <span
        style={{
          width: 8,
          height: 8,
          borderRadius: 2,
          backgroundColor: color,
          display: "inline-block",
        }}
      />
      <span style={{ color: "var(--p-ink)" }}>{label}</span>
    </span>
  );
}
