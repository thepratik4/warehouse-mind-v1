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

export interface CongestedCell {
  position: GridPosition;
  traffic_density: number;
}

export interface SimulationEvent {
  id: number;
  timestep: number;
  type: string;
  robot_id: number | null;
  order_id: number | null;
  position: GridPosition | null;
  message: string;
}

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
  congested_cells: CongestedCell[];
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
  obstacle_detections: number;
  congestion_events: number;
  intersection_arbitrations: number;
  active_congested_cells: number;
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
  robot_speed_multiplier: number;
  order_arrival_rate: number;
  active_scenario: string;
  warehouse: WarehouseState;
  robots: RobotState[];
  orders: OrderState[];
  metrics: PerformanceMetrics;
  recent_events: SimulationEvent[];
}

export interface SimulationWsMessage {
  type: string;
  data?: SimulationState;
}
