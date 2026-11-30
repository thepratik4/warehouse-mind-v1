import { useGLTF } from "@react-three/drei";
import { Component, Suspense, useEffect, useMemo, useState, type ReactNode } from "react";
import * as THREE from "three";

export interface WarehouseAssetProps {
  /** Public URL to the local .glb/.gltf file, e.g. "/models/robots/robot_model.glb". */
  url: string;
  /** Optional target bounding dimensions [x, y, z] in world meters after grounding. */
  fitSize?: [number, number, number];
  /** If true, scales uniformly to fit within `fitSize` instead of stretching axes independently. */
  preserveAspect?: boolean;
  /** Uniform multiplier applied after `fitSize` (or standalone scale when `fitSize` is omitted). */
  scale?: number | [number, number, number];
  /** Euler rotation offset [rx, ry, rz] applied to the normalized model. */
  rotationOffset?: [number, number, number];
  /** World position offset [px, py, pz]. */
  position?: [number, number, number];
  /** Shift model so bottom rests at y = 0 and X/Z center rests at 0. */
  groundAlign?: boolean;
  castShadow?: boolean;
  receiveShadow?: boolean;
  /** Optional procedural fallback rendered while loading, on HTTP 404/HTML fallback, or on error. */
  fallback?: ReactNode;
}

type ProbeState = "checking" | "available" | "missing";

const assetAvailabilityCache = new Map<string, boolean>();
const assetAvailabilityPromises = new Map<string, Promise<boolean>>();

/**
 * Checks whether a static model URL resolves to a binary/glTF response rather than Vite's
 * HTML SPA fallback (`index.html`). Results are cached per session so zero extra requests occur
 * when spawning 20+ robots or dozens of rack instances.
 */
export function probeModelAsset(url: string): Promise<boolean> {
  const cached = assetAvailabilityCache.get(url);
  if (cached !== undefined) {
    return Promise.resolve(cached);
  }
  const existing = assetAvailabilityPromises.get(url);
  if (existing) {
    return existing;
  }

  const promise = fetch(url, { method: "HEAD" })
    .then((res) => {
      const contentType = (res.headers.get("content-type") ?? "").toLowerCase();
      const contentLengthHeader = res.headers.get("content-length");
      const contentLength = contentLengthHeader ? Number(contentLengthHeader) : null;
      const isHtmlFallback = contentType.includes("text/html");
      const ok = res.ok && !isHtmlFallback && (contentLength === null || contentLength > 64);
      assetAvailabilityCache.set(url, ok);
      if (ok) {
        useGLTF.preload(url);
      }
      return ok;
    })
    .catch(() => {
      assetAvailabilityCache.set(url, false);
      return false;
    });

  assetAvailabilityPromises.set(url, promise);
  return promise;
}

interface ErrorBoundaryState {
  hasError: boolean;
}

class AssetErrorBoundary extends Component<
  { fallback: ReactNode; children: ReactNode },
  ErrorBoundaryState
> {
  state: ErrorBoundaryState = { hasError: false };

  static getDerivedStateFromError(): ErrorBoundaryState {
    return { hasError: true };
  }

  render() {
    if (this.state.hasError) {
      return <>{this.props.fallback}</>;
    }
    return <>{this.props.children}</>;
  }
}

function LoadedGltfAsset({
  url,
  fitSize,
  preserveAspect = true,
  scale = 1,
  rotationOffset = [0, 0, 0],
  groundAlign = true,
  castShadow = true,
  receiveShadow = true,
}: Omit<WarehouseAssetProps, "position" | "fallback">) {
  const gltf = useGLTF(url);

  const normalized = useMemo(() => {
    const clone = gltf.scene.clone(true);
    clone.traverse((node) => {
      if ((node as THREE.Mesh).isMesh) {
        const mesh = node as THREE.Mesh;
        mesh.castShadow = castShadow;
        mesh.receiveShadow = receiveShadow;
      }
    });

    // Apply initial rotation offset before measuring footprint so fitSize maps to scene axes
    const rotGroup = new THREE.Group();
    clone.rotation.set(rotationOffset[0], rotationOffset[1], rotationOffset[2]);
    rotGroup.add(clone);
    rotGroup.updateMatrixWorld(true);

    const box = new THREE.Box3().setFromObject(rotGroup);
    const size = new THREE.Vector3();
    const center = new THREE.Vector3();
    box.getSize(size);
    box.getCenter(center);

    const scaleMultiplier = Array.isArray(scale) ? scale : [scale, scale, scale];
    let sx = scaleMultiplier[0];
    let sy = scaleMultiplier[1];
    let sz = scaleMultiplier[2];

    if (fitSize) {
      const rx = size.x > 1e-4 ? fitSize[0] / size.x : 1;
      const ry = size.y > 1e-4 ? fitSize[1] / size.y : 1;
      const rz = size.z > 1e-4 ? fitSize[2] / size.z : 1;
      if (preserveAspect) {
        const uniform = Math.min(rx, ry, rz);
        sx *= uniform;
        sy *= uniform;
        sz *= uniform;
      } else {
        sx *= rx;
        sy *= ry;
        sz *= rz;
      }
    }

    if (groundAlign) {
      clone.position.set(
        clone.position.x - center.x,
        clone.position.y - box.min.y,
        clone.position.z - center.z
      );
    }

    return {
      object: rotGroup,
      computedScale: [sx, sy, sz] as [number, number, number],
    };
  }, [
    castShadow,
    fitSize,
    gltf.scene,
    groundAlign,
    preserveAspect,
    receiveShadow,
    rotationOffset,
    scale,
  ]);

  return <primitive object={normalized.object} scale={normalized.computedScale} />;
}

/**
 * Reusable GLTF/GLB asset wrapper with session-cached availability probing, bounding-box
 * grounding (`min.y -> 0`), safe scene cloning per instance, Suspense, ErrorBoundary, and
 * seamless fallback geometry when a local model file is absent.
 */
export function WarehouseAsset({
  url,
  position = [0, 0, 0],
  fallback = null,
  ...rest
}: WarehouseAssetProps) {
  const cached = assetAvailabilityCache.get(url);
  const [probeState, setProbeState] = useState<ProbeState>(
    cached === undefined ? "checking" : cached ? "available" : "missing"
  );

  useEffect(() => {
    let mounted = true;
    const known = assetAvailabilityCache.get(url);
    if (known !== undefined) {
      setProbeState(known ? "available" : "missing");
      return;
    }
    setProbeState("checking");
    void probeModelAsset(url).then((available) => {
      if (mounted) {
        setProbeState(available ? "available" : "missing");
      }
    });
    return () => {
      mounted = false;
    };
  }, [url]);

  if (probeState !== "available") {
    return <group position={position}>{fallback}</group>;
  }

  return (
    <group position={position}>
      <AssetErrorBoundary fallback={fallback}>
        <Suspense fallback={fallback}>
          <LoadedGltfAsset url={url} {...rest} />
        </Suspense>
      </AssetErrorBoundary>
    </group>
  );
}
