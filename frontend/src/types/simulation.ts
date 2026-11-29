export interface GridPosition {
  x: number;
  y: number;
}

export type RobotStatus =
  | "Idle"
  | "Moving"
  | "Waiting"
  | "Charging"
  | "Blocked"
  | "OutOfBattery";

export type TaskUrgency = "Low" | "Normal" | "High" | "Critical";

export type OrderStatus =
  | "Created"
  | "Queued"
  | "Assigned"
  | "Picking"
  | "Delivering"
  | "Completed";

export type SimulationRunState = "Idle" | "Running" | "Paused";

export interface RobotState {
  id: number;
  position: GridPosition;
  destination: GridPosition | null;
  battery_percentage: number;
  movement_speed: number;
  status: RobotStatus;
  urgency: TaskUrgency;
  waiting_steps: number;
  remaining_waypoints: number;
  total_cells_traveled: number;
  completed_orders_count: number;
  available: boolean;
  route: GridPosition[];
}

export interface WarehouseState {
  width: number;
  height: number;
  rows: string[];
  ascii: string;
  pickup_stations: GridPosition[];
  drop_off_stations: GridPosition[];
  charging_stations: GridPosition[];
  temporary_obstacles: GridPosition[];
}

export interface OrderState {
  id: number;
  priority: TaskUrgency;
  pickup_location: GridPosition;
  drop_off_location: GridPosition;
  creation_timestep: number;
  status: OrderStatus;
  assigned_robot: number | null;
  reassignment_count: number;
  completion_duration_steps: number | null;
}

export interface SimulationMetrics {
  total_steps: number;
  vertex_collisions: number;
  edge_swap_collisions: number;
  total_collisions: number;
  wait_events: number;
  replan_events: number;
  deadlocks_detected: number;
  deadlocks_resolved: number;
  max_waiting_duration: number;
}

export interface SchedulerStatistics {
  orders_created: number;
  orders_completed: number;
  average_completion_time: number;
  robot_utilization: number;
  average_distance_travelled: number;
  unassigned_orders: number;
  orders_reassigned: number;
  charging_dispatches: number;
}

export interface PerformanceMetrics {
  simulation: SimulationMetrics;
  scheduler: SchedulerStatistics;
}

export interface SimulationState {
  run_state: SimulationRunState;
  timestep: number;
  simulation_time_seconds: number;
  speed_hz: number;
  warehouse: WarehouseState;
  robots: RobotState[];
  orders: OrderState[];
  metrics: PerformanceMetrics;
}

export interface SimulationWsMessage {
  type: "snapshot" | "step" | "state" | "started" | "paused" | "resumed" | "reset" | "robot_spawned" | "robot_updated" | "order_created" | "orders_generated" | "obstacle_placed" | "obstacle_removed" | "speed_updated" | "warehouse_loaded" | "pong";
  data?: SimulationState;
}
