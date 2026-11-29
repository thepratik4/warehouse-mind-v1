"""Async background simulation runner and WebSocket broadcaster backed by C++."""

from __future__ import annotations

import asyncio
import contextlib
from pathlib import Path
from typing import Any

from fastapi import WebSocket

from .engine_loader import default_map_path, load_warehousemind_module
from .schemas import (
    serialize_event,
    serialize_full_snapshot,
    serialize_metrics,
    serialize_order,
    serialize_robot,
    serialize_warehouse,
)


class SimulationService:
    """Coordinates async FastAPI requests, background stepping, and WebSocket updates."""

    def __init__(self, initial_speed_hz: float = 4.0) -> None:
        self._wm = load_warehousemind_module()
        map_file = default_map_path()
        if map_file.exists():
            self._controller = self._wm.SimulationController.from_map_file(map_file)
        else:
            cfg = self._wm.WarehouseConfig.create_empty(30, 30, True)
            self._controller = self._wm.SimulationController(cfg)

        self._speed_hz = float(initial_speed_hz)
        self._clients: set[WebSocket] = set()
        self._loop_task: asyncio.Task[None] | None = None
        self._stop_event = asyncio.Event()
        self._step_lock = asyncio.Lock()

    @property
    def speed_hz(self) -> float:
        return self._speed_hz

    def set_speed_hz(self, speed_hz: float) -> float:
        if speed_hz <= 0.0 or speed_hz > 120.0:
            raise ValueError("speed_hz must be within (0.0, 120.0].")
        self._speed_hz = float(speed_hz)
        return self._speed_hz

    async def start_background_loop(self) -> None:
        if self._loop_task is not None and not self._loop_task.done():
            return
        self._stop_event.clear()
        self._loop_task = asyncio.create_task(self._run_loop())

    async def stop_background_loop(self) -> None:
        self._stop_event.set()
        if self._loop_task is not None:
            self._loop_task.cancel()
            with contextlib.suppress(asyncio.CancelledError):
                await self._loop_task
            self._loop_task = None

    async def _run_loop(self) -> None:
        while not self._stop_event.is_set():
            try:
                if self._controller.run_state() == self._wm.SimulationRunState.Running:
                    async with self._step_lock:
                        await asyncio.to_thread(self._controller.step)
                    await self.broadcast_state(event_type="step")
                await asyncio.sleep(1.0 / self._speed_hz)
            except asyncio.CancelledError:
                raise
            except Exception:
                # Keep the background runner alive on unexpected transient errors
                await asyncio.sleep(0.1)

    async def register_client(self, websocket: WebSocket) -> None:
        await websocket.accept()
        self._clients.add(websocket)
        payload = {"type": "snapshot", "data": await self.get_state_dict()}
        await websocket.send_json(payload)

    def unregister_client(self, websocket: WebSocket) -> None:
        self._clients.discard(websocket)

    async def broadcast_state(self, event_type: str = "state") -> None:
        if not self._clients:
            return
        payload = {"type": event_type, "data": await self.get_state_dict()}
        stale: list[WebSocket] = []
        for ws in list(self._clients):
            try:
                await ws.send_json(payload)
            except Exception:
                stale.append(ws)
        for ws in stale:
            self._clients.discard(ws)

    def _to_urgency(self, name: str) -> Any:
        mapping = {
            "Low": self._wm.TaskUrgency.Low,
            "Normal": self._wm.TaskUrgency.Normal,
            "High": self._wm.TaskUrgency.High,
            "Critical": self._wm.TaskUrgency.Critical,
        }
        if name not in mapping:
            raise ValueError(f"Unsupported priority '{name}'.")
        return mapping[name]

    async def create_simulation(
        self,
        *,
        map_path: str | None = None,
        ascii_lines: list[str] | None = None,
        width: int | None = None,
        height: int | None = None,
        with_border_walls: bool = True,
        speed_hz: float | None = None,
    ) -> dict[str, Any]:
        async with self._step_lock:
            self._controller.pause()
            if ascii_lines is not None:
                await asyncio.to_thread(self._controller.load_warehouse_from_ascii, ascii_lines)
            elif map_path is not None:
                await asyncio.to_thread(self._controller.load_warehouse_from_file, Path(map_path))
            elif width is not None and height is not None:
                cfg = self._wm.WarehouseConfig.create_empty(width, height, with_border_walls)
                await asyncio.to_thread(self._controller.load_warehouse_config, cfg)
            else:
                default_file = default_map_path()
                if default_file.exists():
                    await asyncio.to_thread(self._controller.load_warehouse_from_file, default_file)
                else:
                    cfg = self._wm.WarehouseConfig.create_empty(30, 30, True)
                    await asyncio.to_thread(self._controller.load_warehouse_config, cfg)

            if speed_hz is not None:
                self.set_speed_hz(speed_hz)

        await self.broadcast_state("reset")
        return await self.get_state_dict()

    async def load_warehouse(
        self, *, map_path: str | None = None, ascii_lines: list[str] | None = None
    ) -> dict[str, Any]:
        async with self._step_lock:
            self._controller.pause()
            if ascii_lines is not None:
                await asyncio.to_thread(self._controller.load_warehouse_from_ascii, ascii_lines)
            elif map_path is not None:
                await asyncio.to_thread(self._controller.load_warehouse_from_file, Path(map_path))
            else:
                raise ValueError("Provide either 'map_path' or 'ascii_lines'.")

        await self.broadcast_state("warehouse_loaded")
        return await self.get_state_dict()

    async def start(self, speed_hz: float | None = None) -> dict[str, Any]:
        if speed_hz is not None:
            self.set_speed_hz(speed_hz)
        self._controller.start()
        await self.broadcast_state("started")
        return await self.get_state_dict()

    async def pause(self) -> dict[str, Any]:
        self._controller.pause()
        await self.broadcast_state("paused")
        return await self.get_state_dict()

    async def resume(self) -> dict[str, Any]:
        self._controller.resume()
        await self.broadcast_state("resumed")
        return await self.get_state_dict()

    async def reset(self) -> dict[str, Any]:
        async with self._step_lock:
            self._controller.reset()
        await self.broadcast_state("reset")
        return await self.get_state_dict()

    async def step_n(self, steps: int) -> dict[str, Any]:
        if steps < 1:
            raise ValueError("steps must be >= 1.")
        async with self._step_lock:
            await asyncio.to_thread(self._controller.step_n, steps)
        await self.broadcast_state("step")
        return await self.get_state_dict()

    async def spawn_robot(
        self,
        *,
        x: int,
        y: int,
        movement_speed: float = 1.0,
        initial_battery: float = 100.0,
    ) -> dict[str, Any]:
        pos = self._wm.GridPosition(x, y)
        robot_id = await asyncio.to_thread(
            self._controller.spawn_robot, pos, movement_speed, initial_battery
        )
        await self.broadcast_state("robot_spawned")
        robots = await self.get_robots_list()
        created = next((r for r in robots if r["id"] == int(robot_id.value)), None)
        return created or {"id": int(robot_id.value), "position": {"x": x, "y": y}}

    async def set_robot_available(self, robot_id: int, available: bool) -> bool:
        rid = self._wm.RobotId(robot_id)
        updated = await asyncio.to_thread(self._controller.set_robot_available, rid, available)
        await self.broadcast_state("robot_updated")
        return bool(updated)

    async def submit_order(
        self,
        *,
        pickup_x: int,
        pickup_y: int,
        drop_off_x: int,
        drop_off_y: int,
        priority: str = "Normal",
    ) -> dict[str, Any]:
        pickup = self._wm.GridPosition(pickup_x, pickup_y)
        drop_off = self._wm.GridPosition(drop_off_x, drop_off_y)
        urgency = self._to_urgency(priority)
        order_id = await asyncio.to_thread(
            self._controller.submit_order, pickup, drop_off, urgency
        )
        await self.broadcast_state("order_created")
        orders = await self.get_orders_list()
        created = next((o for o in orders if o["id"] == int(order_id.value)), None)
        return created or {"id": int(order_id.value)}

    async def generate_orders(self, *, count: int, seed: int = 42) -> list[dict[str, Any]]:
        if count < 1:
            raise ValueError("count must be >= 1.")
        order_ids = await asyncio.to_thread(self._controller.generate_orders, count, seed)
        id_set = {int(oid.value) for oid in order_ids}
        await self.broadcast_state("orders_generated")
        orders = await self.get_orders_list()
        return [o for o in orders if o["id"] in id_set]

    async def place_obstacle(self, x: int, y: int) -> bool:
        pos = self._wm.GridPosition(x, y)
        placed = await asyncio.to_thread(self._controller.place_temporary_obstacle, pos)
        await self.broadcast_state("obstacle_placed")
        return bool(placed)

    async def remove_obstacle(self, x: int, y: int) -> bool:
        pos = self._wm.GridPosition(x, y)
        removed = await asyncio.to_thread(self._controller.remove_temporary_obstacle, pos)
        await self.broadcast_state("obstacle_removed")
        return bool(removed)

    def available_scenarios(self) -> list[str]:
        return list(self._wm.SimulationController.available_scenarios())

    async def load_scenario(self, scenario_name: str) -> dict[str, Any]:
        async with self._step_lock:
            self._controller.pause()
            await asyncio.to_thread(
                self._controller.load_scenario, scenario_name, default_map_path()
            )
        await self.broadcast_state("scenario_loaded")
        return await self.get_state_dict()

    async def spawn_random_obstacles(self, count: int, seed: int = 42) -> int:
        placed = await asyncio.to_thread(
            self._controller.spawn_random_temporary_obstacles, count, seed
        )
        await self.broadcast_state("obstacles_spawned")
        return int(placed)

    async def clear_obstacles(self) -> int:
        removed = await asyncio.to_thread(self._controller.clear_temporary_obstacles)
        await self.broadcast_state("obstacles_cleared")
        return int(removed)

    async def disable_aisle(self, row_y: int) -> int:
        placed = await asyncio.to_thread(self._controller.disable_aisle_row, row_y)
        await self.broadcast_state("aisle_disabled")
        return int(placed)

    async def enable_aisle(self, row_y: int) -> int:
        removed = await asyncio.to_thread(self._controller.enable_aisle_row, row_y)
        await self.broadcast_state("aisle_enabled")
        return int(removed)

    async def set_fleet_speed(self, movement_speed: float) -> dict[str, Any]:
        await asyncio.to_thread(self._controller.set_all_robots_speed, movement_speed)
        await self.broadcast_state("fleet_speed_updated")
        return await self.get_state_dict()

    async def set_fleet_size(self, target_count: int) -> dict[str, Any]:
        async with self._step_lock:
            await asyncio.to_thread(self._controller.set_fleet_size, target_count)
        await self.broadcast_state("fleet_resized")
        return await self.get_state_dict()

    async def set_order_arrival_rate(self, orders_per_step: float) -> dict[str, Any]:
        await asyncio.to_thread(self._controller.set_order_arrival_rate, orders_per_step)
        await self.broadcast_state("arrival_rate_updated")
        return await self.get_state_dict()

    async def spawn_emergency_order(self) -> dict[str, Any]:
        oid = await asyncio.to_thread(self._controller.spawn_emergency_order, 101)
        await self.broadcast_state("emergency_order_created")
        orders = await self.get_orders_list()
        created = next((o for o in orders if o["id"] == int(oid.value)), None)
        return created or {"id": int(oid.value)}

    async def block_charging_station(
        self, x: int | None = None, y: int | None = None
    ) -> dict[str, int] | None:
        pos = self._wm.GridPosition(x, y) if x is not None and y is not None else None
        blocked = await asyncio.to_thread(self._controller.block_charging_station, pos)
        await self.broadcast_state("charger_blocked")
        if blocked is None:
            return None
        return {"x": int(blocked.x), "y": int(blocked.y)}

    async def unblock_charging_stations(self) -> int:
        count = await asyncio.to_thread(self._controller.unblock_charging_stations)
        await self.broadcast_state("charger_unblocked")
        return int(count)

    async def get_events_list(self, limit: int = 80) -> list[dict[str, Any]]:
        events = await asyncio.to_thread(self._controller.get_events, limit)
        return [serialize_event(ev) for ev in events]

    async def get_state_dict(self) -> dict[str, Any]:
        snapshot = await asyncio.to_thread(self._controller.get_full_snapshot)
        return serialize_full_snapshot(snapshot, self._speed_hz)

    async def get_robots_list(self) -> list[dict[str, Any]]:
        robots = await asyncio.to_thread(self._controller.get_robot_states)
        return [serialize_robot(r) for r in robots]

    async def get_orders_list(self) -> list[dict[str, Any]]:
        orders = await self.get_orders_raw()
        return [serialize_order(o) for o in orders]

    async def get_orders_raw(self) -> list[Any]:
        return await asyncio.to_thread(self._controller.get_orders)

    async def get_warehouse_dict(self) -> dict[str, Any]:
        wh = await asyncio.to_thread(self._controller.get_warehouse_state)
        return serialize_warehouse(wh)

    async def get_metrics_dict(self) -> dict[str, Any]:
        metrics = await asyncio.to_thread(self._controller.get_metrics)
        return serialize_metrics(metrics)
