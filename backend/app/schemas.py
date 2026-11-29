"""Pydantic schemas and C++-to-JSON serializers for the WarehouseMind API."""

from __future__ import annotations

from typing import Any, Literal

from pydantic import BaseModel, Field


PriorityLiteral = Literal["Low", "Normal", "High", "Critical"]


class GridPositionSchema(BaseModel):
    x: int
    y: int


class CreateSimulationRequest(BaseModel):
    map_path: str | None = Field(default=None, description="Optional path to a .map layout file.")
    ascii_lines: list[str] | None = Field(
        default=None, description="Optional ASCII grid lines defining the warehouse."
    )
    width: int | None = Field(default=None, ge=1, le=200)
    height: int | None = Field(default=None, ge=1, le=200)
    with_border_walls: bool = True
    speed_hz: float | None = Field(default=None, gt=0.0, le=120.0)


class LoadWarehouseRequest(BaseModel):
    map_path: str | None = None
    ascii_lines: list[str] | None = None


class LoadScenarioRequest(BaseModel):
    scenario_name: str


class StartSimulationRequest(BaseModel):
    speed_hz: float | None = Field(default=None, gt=0.0, le=120.0)


class SpeedConfigRequest(BaseModel):
    speed_hz: float = Field(gt=0.0, le=120.0, description="Simulation timesteps per second.")


class RobotSpeedRequest(BaseModel):
    movement_speed: float = Field(gt=0.0, le=10.0, description="Robot speed in cells/second.")


class FleetSizeRequest(BaseModel):
    target_count: int = Field(ge=0, le=50)


class OrderArrivalRateRequest(BaseModel):
    orders_per_step: float = Field(ge=0.0, le=5.0)


class StepSimulationRequest(BaseModel):
    steps: int = Field(default=1, ge=1, le=1000)


class SpawnRobotRequest(BaseModel):
    x: int
    y: int
    movement_speed: float = Field(default=1.0, gt=0.0)
    initial_battery: float = Field(default=100.0, ge=0.0, le=100.0)


class RobotAvailabilityRequest(BaseModel):
    available: bool


class CreateOrderRequest(BaseModel):
    pickup: GridPositionSchema
    drop_off: GridPositionSchema
    priority: PriorityLiteral = "Normal"


class GenerateOrdersRequest(BaseModel):
    count: int = Field(default=5, ge=1, le=500)
    seed: int = 42


class ObstacleRequest(BaseModel):
    x: int
    y: int


class RandomObstaclesRequest(BaseModel):
    count: int = Field(default=3, ge=1, le=100)
    seed: int = 42


class AisleToggleRequest(BaseModel):
    row_y: int = Field(ge=1)


class BlockChargerRequest(BaseModel):
    x: int | None = None
    y: int | None = None


class CongestedCellSchema(BaseModel):
    position: GridPositionSchema
    traffic_density: float


class SimulationEventSchema(BaseModel):
    id: int
    timestep: int
    type: str
    robot_id: int | None
    order_id: int | None
    position: GridPositionSchema | None
    message: str


class RobotStateSchema(BaseModel):
    id: int
    position: GridPositionSchema
    destination: GridPositionSchema | None
    battery_percentage: float
    movement_speed: float
    status: str
    urgency: str
    waiting_steps: int
    remaining_waypoints: int
    total_cells_traveled: int
    completed_orders_count: int
    available: bool
    route: list[GridPositionSchema]


class WarehouseStateSchema(BaseModel):
    width: int
    height: int
    rows: list[str]
    ascii: str
    pickup_stations: list[GridPositionSchema]
    drop_off_stations: list[GridPositionSchema]
    charging_stations: list[GridPositionSchema]
    temporary_obstacles: list[GridPositionSchema]
    congested_cells: list[CongestedCellSchema]


class OrderStateSchema(BaseModel):
    id: int
    priority: str
    pickup_location: GridPositionSchema
    drop_off_location: GridPositionSchema
    creation_timestep: int
    status: str
    assigned_robot: int | None
    reassignment_count: int
    completion_duration_steps: int | None


class SimulationMetricsSchema(BaseModel):
    total_steps: int
    vertex_collisions: int
    edge_swap_collisions: int
    total_collisions: int
    wait_events: int
    replan_events: int
    deadlocks_detected: int
    deadlocks_resolved: int
    max_waiting_duration: int
    obstacle_detections: int
    congestion_events: int
    intersection_arbitrations: int
    active_congested_cells: int


class SchedulerStatisticsSchema(BaseModel):
    orders_created: int
    orders_completed: int
    average_completion_time: float
    robot_utilization: float
    average_distance_travelled: float
    unassigned_orders: int
    orders_reassigned: int
    charging_dispatches: int


class PerformanceMetricsSchema(BaseModel):
    simulation: SimulationMetricsSchema
    scheduler: SchedulerStatisticsSchema


class SimulationStateSchema(BaseModel):
    run_state: str
    timestep: int
    simulation_time_seconds: float
    speed_hz: float
    robot_speed_multiplier: float
    order_arrival_rate: float
    active_scenario: str
    warehouse: WarehouseStateSchema
    robots: list[RobotStateSchema]
    orders: list[OrderStateSchema]
    metrics: PerformanceMetricsSchema
    recent_events: list[SimulationEventSchema]


def _pos_dict(pos: Any) -> dict[str, int]:
    return {"x": int(pos.x), "y": int(pos.y)}


def serialize_robot(robot: Any) -> dict[str, Any]:
    return {
        "id": int(robot.id.value),
        "position": _pos_dict(robot.position),
        "destination": _pos_dict(robot.destination) if robot.destination is not None else None,
        "battery_percentage": float(robot.battery_percentage),
        "movement_speed": float(robot.movement_speed),
        "status": robot.status.name,
        "urgency": robot.urgency.name,
        "waiting_steps": int(robot.waiting_steps),
        "remaining_waypoints": int(robot.remaining_waypoints),
        "total_cells_traveled": int(robot.total_cells_traveled),
        "completed_orders_count": int(robot.completed_orders_count),
        "available": bool(robot.available),
        "route": [_pos_dict(wp) for wp in robot.route],
    }


def serialize_warehouse(wh: Any) -> dict[str, Any]:
    return {
        "width": int(wh.width),
        "height": int(wh.height),
        "rows": list(wh.rows),
        "ascii": str(wh.ascii),
        "pickup_stations": [_pos_dict(p) for p in wh.pickup_stations],
        "drop_off_stations": [_pos_dict(p) for p in wh.drop_off_stations],
        "charging_stations": [_pos_dict(p) for p in wh.charging_stations],
        "temporary_obstacles": [_pos_dict(p) for p in wh.temporary_obstacles],
        "congested_cells": [
            {"position": _pos_dict(c.position), "traffic_density": float(c.traffic_density)}
            for c in wh.congested_cells
        ],
    }


def serialize_order(order: Any) -> dict[str, Any]:
    return {
        "id": int(order.id.value),
        "priority": order.priority.name,
        "pickup_location": _pos_dict(order.pickup_location),
        "drop_off_location": _pos_dict(order.drop_off_location),
        "creation_timestep": int(order.creation_timestep),
        "status": order.status.name,
        "assigned_robot": (
            int(order.assigned_robot.value) if order.assigned_robot is not None else None
        ),
        "reassignment_count": int(order.reassignment_count),
        "completion_duration_steps": (
            int(order.completion_duration_steps)
            if order.completion_duration_steps is not None
            else None
        ),
    }


def serialize_event(ev: Any) -> dict[str, Any]:
    return {
        "id": int(ev.id),
        "timestep": int(ev.timestep),
        "type": ev.type.name,
        "robot_id": int(ev.robot_id.value) if ev.robot_id is not None else None,
        "order_id": int(ev.order_id) if ev.order_id is not None else None,
        "position": _pos_dict(ev.position) if ev.position is not None else None,
        "message": str(ev.message),
    }


def serialize_metrics(metrics: Any) -> dict[str, Any]:
    sim = metrics.simulation
    sched = metrics.scheduler
    return {
        "simulation": {
            "total_steps": int(sim.total_steps),
            "vertex_collisions": int(sim.vertex_collisions),
            "edge_swap_collisions": int(sim.edge_swap_collisions),
            "total_collisions": int(sim.total_collisions()),
            "wait_events": int(sim.wait_events),
            "replan_events": int(sim.replan_events),
            "deadlocks_detected": int(sim.deadlocks_detected),
            "deadlocks_resolved": int(sim.deadlocks_resolved),
            "max_waiting_duration": int(sim.max_waiting_duration),
            "obstacle_detections": int(sim.obstacle_detections),
            "congestion_events": int(sim.congestion_events),
            "intersection_arbitrations": int(sim.intersection_arbitrations),
            "active_congested_cells": int(sim.active_congested_cells),
        },
        "scheduler": {
            "orders_created": int(sched.orders_created),
            "orders_completed": int(sched.orders_completed),
            "average_completion_time": float(sched.average_completion_time),
            "robot_utilization": float(sched.robot_utilization),
            "average_distance_travelled": float(sched.average_distance_travelled),
            "unassigned_orders": int(sched.unassigned_orders),
            "orders_reassigned": int(sched.orders_reassigned),
            "charging_dispatches": int(sched.charging_dispatches),
        },
    }


def serialize_full_snapshot(snapshot: Any, speed_hz: float) -> dict[str, Any]:
    return {
        "run_state": snapshot.run_state.name,
        "timestep": int(snapshot.timestep),
        "simulation_time_seconds": float(snapshot.simulation_time_seconds),
        "speed_hz": float(speed_hz),
        "robot_speed_multiplier": float(snapshot.robot_speed_multiplier),
        "order_arrival_rate": float(snapshot.order_arrival_rate),
        "active_scenario": str(snapshot.active_scenario),
        "warehouse": serialize_warehouse(snapshot.warehouse),
        "robots": [serialize_robot(r) for r in snapshot.robots],
        "orders": [serialize_order(o) for o in snapshot.orders],
        "metrics": serialize_metrics(snapshot.metrics),
        "recent_events": [serialize_event(ev) for ev in snapshot.recent_events],
    }
