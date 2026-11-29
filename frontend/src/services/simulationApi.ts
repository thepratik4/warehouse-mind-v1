import type {
  OrderState,
  RobotState,
  SimulationState,
  TaskUrgency,
} from "../types/simulation";

const API_BASE =
  (import.meta.env.VITE_API_BASE_URL as string | undefined)?.replace(/\/$/, "") ?? "";

function resolveWsUrl(): string {
  const configured = import.meta.env.VITE_WS_URL as string | undefined;
  if (configured) {
    return configured;
  }
  if (API_BASE) {
    return `${API_BASE.replace(/^http/, "ws")}/ws/simulation`;
  }
  const protocol = window.location.protocol === "https:" ? "wss:" : "ws:";
  return `${protocol}//${window.location.host}/ws/simulation`;
}

async function requestJson<T>(path: string, init?: RequestInit): Promise<T> {
  const response = await fetch(`${API_BASE}${path}`, {
    headers: {
      "Content-Type": "application/json",
      ...(init?.headers ?? {}),
    },
    ...init,
  });

  if (!response.ok) {
    let detail = `Request failed (${response.status})`;
    try {
      const errBody = (await response.json()) as { detail?: string };
      if (errBody.detail) {
        detail = errBody.detail;
      }
    } catch {
      // Fallback to HTTP status message
    }
    throw new Error(detail);
  }

  return (await response.json()) as T;
}

export const simulationApi = {
  getState: (): Promise<SimulationState> => requestJson("/api/simulation/state"),

  getScenarios: (): Promise<{ scenarios: string[] }> => requestJson("/api/scenarios"),

  loadScenario: (scenarioName: string): Promise<SimulationState> =>
    requestJson("/api/simulation/scenario", {
      method: "POST",
      body: JSON.stringify({ scenario_name: scenarioName }),
    }),

  start: (speedHz?: number): Promise<SimulationState> =>
    requestJson("/api/simulation/start", {
      method: "POST",
      body: JSON.stringify(speedHz !== undefined ? { speed_hz: speedHz } : {}),
    }),

  pause: (): Promise<SimulationState> =>
    requestJson("/api/simulation/pause", { method: "POST" }),

  resume: (): Promise<SimulationState> =>
    requestJson("/api/simulation/resume", { method: "POST" }),

  reset: (): Promise<SimulationState> =>
    requestJson("/api/simulation/reset", { method: "POST" }),

  step: (steps = 1): Promise<SimulationState> =>
    requestJson("/api/simulation/step", {
      method: "POST",
      body: JSON.stringify({ steps }),
    }),

  setSpeed: (speedHz: number): Promise<{ speed_hz: number }> =>
    requestJson("/api/simulation/speed", {
      method: "POST",
      body: JSON.stringify({ speed_hz: speedHz }),
    }),

  spawnRobot: (
    x: number,
    y: number,
    movementSpeed = 1.0,
    initialBattery = 100.0
  ): Promise<RobotState> =>
    requestJson("/api/robots", {
      method: "POST",
      body: JSON.stringify({
        x,
        y,
        movement_speed: movementSpeed,
        initial_battery: initialBattery,
      }),
    }),

  setRobotAvailability: (
    robotId: number,
    available: boolean
  ): Promise<{ robot_id: number; available: boolean; updated: boolean }> =>
    requestJson(`/api/robots/${robotId}/availability`, {
      method: "POST",
      body: JSON.stringify({ available }),
    }),

  setFleetSpeed: (movementSpeed: number): Promise<SimulationState> =>
    requestJson("/api/robots/speed", {
      method: "POST",
      body: JSON.stringify({ movement_speed: movementSpeed }),
    }),

  setFleetSize: (targetCount: number): Promise<SimulationState> =>
    requestJson("/api/robots/fleet-size", {
      method: "POST",
      body: JSON.stringify({ target_count: targetCount }),
    }),

  submitOrder: (
    pickup: { x: number; y: number },
    dropOff: { x: number; y: number },
    priority: TaskUrgency = "Normal"
  ): Promise<OrderState> =>
    requestJson("/api/orders", {
      method: "POST",
      body: JSON.stringify({ pickup, drop_off: dropOff, priority }),
    }),

  generateOrders: (count = 1, seed?: number): Promise<OrderState[]> =>
    requestJson("/api/orders/generate", {
      method: "POST",
      body: JSON.stringify({ count, seed: seed ?? Math.floor(Math.random() * 100000) }),
    }),

  setOrderArrivalRate: (ordersPerStep: number): Promise<SimulationState> =>
    requestJson("/api/orders/arrival-rate", {
      method: "POST",
      body: JSON.stringify({ orders_per_step: ordersPerStep }),
    }),

  spawnEmergencyOrder: (): Promise<OrderState> =>
    requestJson("/api/orders/emergency", { method: "POST" }),

  placeObstacle: (x: number, y: number): Promise<{ placed: boolean }> =>
    requestJson("/api/obstacles", {
      method: "POST",
      body: JSON.stringify({ x, y }),
    }),

  removeObstacle: (x: number, y: number): Promise<{ removed: boolean }> =>
    requestJson(`/api/obstacles?x=${x}&y=${y}`, {
      method: "DELETE",
    }),

  spawnRandomObstacles: (count = 3, seed?: number): Promise<{ placed: number }> =>
    requestJson("/api/obstacles/random", {
      method: "POST",
      body: JSON.stringify({ count, seed: seed ?? Math.floor(Math.random() * 100000) }),
    }),

  clearObstacles: (): Promise<{ removed: number }> =>
    requestJson("/api/obstacles/all", { method: "DELETE" }),

  disableAisle: (rowY: number): Promise<{ row_y: number; obstacles_placed: number }> =>
    requestJson("/api/aisles/disable", {
      method: "POST",
      body: JSON.stringify({ row_y: rowY }),
    }),

  enableAisle: (rowY: number): Promise<{ row_y: number; obstacles_removed: number }> =>
    requestJson("/api/aisles/enable", {
      method: "POST",
      body: JSON.stringify({ row_y: rowY }),
    }),

  blockChargingStation: (): Promise<{ blocked: boolean; position: { x: number; y: number } }> =>
    requestJson("/api/charging/block", {
      method: "POST",
      body: JSON.stringify({}),
    }),

  unblockChargingStations: (): Promise<{ unblocked: number }> =>
    requestJson("/api/charging/unblock", { method: "POST" }),

  wsUrl: resolveWsUrl,
};
