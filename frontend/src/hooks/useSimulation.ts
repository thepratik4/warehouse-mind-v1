import { useCallback, useEffect, useRef, useState } from "react";
import { simulationApi } from "../services/simulationApi";
import type {
  GridPosition,
  SimulationState,
  SimulationWsMessage,
  TaskUrgency,
} from "../types/simulation";

export type ConnectionStatus = "connecting" | "live" | "disconnected";

function findNextSpawnCell(state: SimulationState): GridPosition | null {
  const occupied = new Set(
    state.robots.map((r) => `${r.position.x},${r.position.y}`)
  );
  const { rows, width, height } = state.warehouse;
  const traversable = new Set([".", "P", "D", "C"]);

  for (let y = 1; y < height - 1; y += 1) {
    const row = rows[y] ?? "";
    for (let x = 1; x < width - 1; x += 1) {
      if (row[x] === "." && !occupied.has(`${x},${y}`)) {
        return { x, y };
      }
    }
  }
  for (let y = 0; y < height; y += 1) {
    const row = rows[y] ?? "";
    for (let x = 0; x < width; x += 1) {
      if (traversable.has(row[x] ?? "") && !occupied.has(`${x},${y}`)) {
        return { x, y };
      }
    }
  }
  return null;
}

export function useSimulation() {
  const [state, setState] = useState<SimulationState | null>(null);
  const [scenarios, setScenarios] = useState<string[]>([
    "standard_30x30",
    "high_density_20",
    "bottleneck_crossroads",
    "charging_stress",
  ]);
  const [selectedRobotId, setSelectedRobotId] = useState<number | null>(null);
  const [connectionStatus, setConnectionStatus] =
    useState<ConnectionStatus>("connecting");
  const [error, setError] = useState<string | null>(null);
  const [isBusy, setIsBusy] = useState(false);

  const lastStateUpdatedAtRef = useRef<number>(performance.now());
  const stateRef = useRef<SimulationState | null>(null);

  const applyState = useCallback((next: SimulationState) => {
    lastStateUpdatedAtRef.current = performance.now();
    stateRef.current = next;
    setState(next);
    setSelectedRobotId((prev) => {
      if (prev === null) return null;
      return next.robots.some((r) => r.id === prev) ? prev : null;
    });
  }, []);

  const refreshState = useCallback(async () => {
    try {
      const fresh = await simulationApi.getState();
      applyState(fresh);
      setError(null);
    } catch (err) {
      setError(err instanceof Error ? err.message : "Failed to reach simulation backend.");
    }
  }, [applyState]);

  useEffect(() => {
    let active = true;
    let ws: WebSocket | null = null;
    let reconnectTimer: number | null = null;

    void refreshState();
    void simulationApi
      .getScenarios()
      .then((res) => {
        if (active && res.scenarios.length > 0) {
          setScenarios(res.scenarios);
        }
      })
      .catch(() => {});

    const connect = () => {
      if (!active) return;
      setConnectionStatus("connecting");
      ws = new WebSocket(simulationApi.wsUrl());

      ws.onopen = () => {
        if (!active) return;
        setConnectionStatus("live");
        setError(null);
      };

      ws.onmessage = (event) => {
        if (!active) return;
        try {
          const msg = JSON.parse(event.data as string) as SimulationWsMessage;
          if (msg.data) {
            applyState(msg.data);
          }
        } catch {
          // Ignore malformed frames
        }
      };

      ws.onerror = () => {
        if (!active) return;
        setConnectionStatus("disconnected");
      };

      ws.onclose = () => {
        if (!active) return;
        setConnectionStatus("disconnected");
        reconnectTimer = window.setTimeout(connect, 1500);
      };
    };

    connect();

    return () => {
      active = false;
      if (reconnectTimer !== null) {
        window.clearTimeout(reconnectTimer);
      }
      ws?.close();
    };
  }, [applyState, refreshState]);

  const runAction = useCallback(
    async <T,>(fn: () => Promise<T>): Promise<T | null> => {
      setIsBusy(true);
      try {
        const result = await fn();
        setError(null);
        return result;
      } catch (err) {
        setError(err instanceof Error ? err.message : "Action failed.");
        return null;
      } finally {
        setIsBusy(false);
      }
    },
    []
  );

  const start = useCallback(
    () =>
      runAction(async () => {
        const next = await simulationApi.start();
        applyState(next);
      }),
    [applyState, runAction]
  );

  const pause = useCallback(
    () =>
      runAction(async () => {
        const next = await simulationApi.pause();
        applyState(next);
      }),
    [applyState, runAction]
  );

  const resume = useCallback(
    () =>
      runAction(async () => {
        const next = await simulationApi.resume();
        applyState(next);
      }),
    [applyState, runAction]
  );

  const step = useCallback(
    (steps = 1) =>
      runAction(async () => {
        const next = await simulationApi.step(steps);
        applyState(next);
      }),
    [applyState, runAction]
  );

  const reset = useCallback(
    () =>
      runAction(async () => {
        const next = await simulationApi.reset();
        setSelectedRobotId(null);
        applyState(next);
      }),
    [applyState, runAction]
  );

  const setSpeed = useCallback(
    (speedHz: number) =>
      runAction(async () => {
        await simulationApi.setSpeed(speedHz);
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const loadScenario = useCallback(
    (name: string) =>
      runAction(async () => {
        const next = await simulationApi.loadScenario(name);
        setSelectedRobotId(null);
        applyState(next);
      }),
    [applyState, runAction]
  );

  const spawnRobot = useCallback(
    (coords?: GridPosition) =>
      runAction(async () => {
        const current = stateRef.current ?? (await simulationApi.getState());
        const target = coords ?? findNextSpawnCell(current);
        if (!target) {
          throw new Error("No unoccupied traversable floor cell available for spawning.");
        }
        const created = await simulationApi.spawnRobot(
          target.x,
          target.y,
          current.robot_speed_multiplier || 1.0,
          100.0
        );
        await refreshState();
        setSelectedRobotId(created.id);
      }),
    [refreshState, runAction]
  );

  const generateOrders = useCallback(
    (count = 1) =>
      runAction(async () => {
        await simulationApi.generateOrders(count);
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const submitOrder = useCallback(
    (pickup: GridPosition, dropOff: GridPosition, priority: TaskUrgency = "Normal") =>
      runAction(async () => {
        await simulationApi.submitOrder(pickup, dropOff, priority);
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const spawnEmergencyOrder = useCallback(
    () =>
      runAction(async () => {
        await simulationApi.spawnEmergencyOrder();
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const toggleRobotAvailability = useCallback(
    (robotId: number, available: boolean) =>
      runAction(async () => {
        await simulationApi.setRobotAvailability(robotId, available);
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const toggleObstacle = useCallback(
    (pos: GridPosition, currentlyObstacle: boolean) =>
      runAction(async () => {
        if (currentlyObstacle) {
          await simulationApi.removeObstacle(pos.x, pos.y);
        } else {
          await simulationApi.placeObstacle(pos.x, pos.y);
        }
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const spawnRandomObstacles = useCallback(
    (count = 3) =>
      runAction(async () => {
        await simulationApi.spawnRandomObstacles(count);
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const clearObstacles = useCallback(
    () =>
      runAction(async () => {
        await simulationApi.clearObstacles();
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const disableAisle = useCallback(
    (rowY: number) =>
      runAction(async () => {
        await simulationApi.disableAisle(rowY);
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const enableAisle = useCallback(
    (rowY: number) =>
      runAction(async () => {
        await simulationApi.enableAisle(rowY);
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const setFleetSpeed = useCallback(
    (movementSpeed: number) =>
      runAction(async () => {
        const next = await simulationApi.setFleetSpeed(movementSpeed);
        applyState(next);
      }),
    [applyState, runAction]
  );

  const setFleetSize = useCallback(
    (targetCount: number) =>
      runAction(async () => {
        const next = await simulationApi.setFleetSize(targetCount);
        applyState(next);
      }),
    [applyState, runAction]
  );

  const setOrderArrivalRate = useCallback(
    (ordersPerStep: number) =>
      runAction(async () => {
        const next = await simulationApi.setOrderArrivalRate(ordersPerStep);
        applyState(next);
      }),
    [applyState, runAction]
  );

  const blockChargingStation = useCallback(
    () =>
      runAction(async () => {
        await simulationApi.blockChargingStation();
        await refreshState();
      }),
    [refreshState, runAction]
  );

  const unblockChargingStations = useCallback(
    () =>
      runAction(async () => {
        await simulationApi.unblockChargingStations();
        await refreshState();
      }),
    [refreshState, runAction]
  );

  return {
    state,
    scenarios,
    selectedRobotId,
    setSelectedRobotId,
    connectionStatus,
    error,
    clearError: () => setError(null),
    isBusy,
    lastStateUpdatedAtRef,
    actions: {
      start,
      pause,
      resume,
      step,
      reset,
      setSpeed,
      loadScenario,
      spawnRobot,
      generateOrders,
      submitOrder,
      spawnEmergencyOrder,
      toggleRobotAvailability,
      toggleObstacle,
      spawnRandomObstacles,
      clearObstacles,
      disableAisle,
      enableAisle,
      setFleetSpeed,
      setFleetSize,
      setOrderArrivalRate,
      blockChargingStation,
      unblockChargingStations,
      refreshState,
    },
  };
}
