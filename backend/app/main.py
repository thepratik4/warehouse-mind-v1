"""FastAPI REST + WebSocket application backed by the WarehouseMind C++20 engine."""

from __future__ import annotations

from contextlib import asynccontextmanager
from typing import Any

from fastapi import FastAPI, HTTPException, Request, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import JSONResponse

from .runner import SimulationService
from .schemas import (
    CreateOrderRequest,
    CreateSimulationRequest,
    GenerateOrdersRequest,
    LoadWarehouseRequest,
    ObstacleRequest,
    OrderStateSchema,
    PerformanceMetricsSchema,
    RobotAvailabilityRequest,
    RobotStateSchema,
    SimulationStateSchema,
    SpawnRobotRequest,
    SpeedConfigRequest,
    StartSimulationRequest,
    StepSimulationRequest,
    WarehouseStateSchema,
)


def create_app(initial_speed_hz: float = 4.0) -> FastAPI:
    service = SimulationService(initial_speed_hz=initial_speed_hz)

    @asynccontextmanager
    async def lifespan(_app: FastAPI):
        await service.start_background_loop()
        try:
            yield
        finally:
            await service.stop_background_loop()

    app = FastAPI(
        title="WarehouseMind Simulation API",
        version="0.1.0",
        description="REST & WebSocket control plane for the WarehouseMind C++20 engine.",
        lifespan=lifespan,
    )
    app.add_middleware(
        CORSMiddleware,
        allow_origins=["*"],
        allow_credentials=True,
        allow_methods=["*"],
        allow_headers=["*"],
    )
    app.state.simulation_service = service

    @app.exception_handler(ValueError)
    async def value_error_handler(_request: Request, exc: ValueError) -> JSONResponse:
        return JSONResponse(status_code=400, content={"detail": str(exc)})

    @app.exception_handler(FileNotFoundError)
    async def file_not_found_handler(_request: Request, exc: FileNotFoundError) -> JSONResponse:
        return JSONResponse(status_code=404, content={"detail": str(exc)})

    @app.exception_handler(RuntimeError)
    async def runtime_error_handler(_request: Request, exc: RuntimeError) -> JSONResponse:
        return JSONResponse(status_code=400, content={"detail": str(exc)})

    @app.get("/health")
    async def health() -> dict[str, Any]:
        return {
            "status": "ok",
            "engine": "warehousemind_py",
            "timestep": int(service._controller.current_timestep()),
        }

    @app.post("/api/simulation/create", response_model=SimulationStateSchema)
    async def create_simulation(payload: CreateSimulationRequest) -> dict[str, Any]:
        return await service.create_simulation(
            map_path=payload.map_path,
            ascii_lines=payload.ascii_lines,
            width=payload.width,
            height=payload.height,
            with_border_walls=payload.with_border_walls,
            speed_hz=payload.speed_hz,
        )

    @app.post("/api/warehouse/load", response_model=SimulationStateSchema)
    async def load_warehouse(payload: LoadWarehouseRequest) -> dict[str, Any]:
        return await service.load_warehouse(
            map_path=payload.map_path,
            ascii_lines=payload.ascii_lines,
        )

    @app.post("/api/simulation/start", response_model=SimulationStateSchema)
    async def start_simulation(
        payload: StartSimulationRequest | None = None,
    ) -> dict[str, Any]:
        speed_hz = payload.speed_hz if payload is not None else None
        return await service.start(speed_hz=speed_hz)

    @app.post("/api/simulation/pause", response_model=SimulationStateSchema)
    async def pause_simulation() -> dict[str, Any]:
        return await service.pause()

    @app.post("/api/simulation/resume", response_model=SimulationStateSchema)
    async def resume_simulation() -> dict[str, Any]:
        return await service.resume()

    @app.post("/api/simulation/reset", response_model=SimulationStateSchema)
    async def reset_simulation() -> dict[str, Any]:
        return await service.reset()

    @app.post("/api/simulation/step", response_model=SimulationStateSchema)
    async def step_simulation(
        payload: StepSimulationRequest | None = None,
    ) -> dict[str, Any]:
        steps = payload.steps if payload is not None else 1
        return await service.step_n(steps)

    @app.post("/api/simulation/speed")
    async def set_simulation_speed(payload: SpeedConfigRequest) -> dict[str, float]:
        updated = service.set_speed_hz(payload.speed_hz)
        await service.broadcast_state("speed_updated")
        return {"speed_hz": updated}

    @app.get("/api/simulation/state", response_model=SimulationStateSchema)
    async def get_simulation_state() -> dict[str, Any]:
        return await service.get_state_dict()

    @app.get("/api/warehouse", response_model=WarehouseStateSchema)
    async def get_warehouse() -> dict[str, Any]:
        return await service.get_warehouse_dict()

    @app.post("/api/robots", response_model=RobotStateSchema, status_code=201)
    async def spawn_robot(payload: SpawnRobotRequest) -> dict[str, Any]:
        return await service.spawn_robot(
            x=payload.x,
            y=payload.y,
            movement_speed=payload.movement_speed,
            initial_battery=payload.initial_battery,
        )

    @app.get("/api/robots", response_model=list[RobotStateSchema])
    async def list_robots() -> list[dict[str, Any]]:
        return await service.get_robots_list()

    @app.post("/api/robots/{robot_id}/availability")
    async def set_robot_availability(
        robot_id: int, payload: RobotAvailabilityRequest
    ) -> dict[str, Any]:
        ok = await service.set_robot_available(robot_id, payload.available)
        return {"robot_id": robot_id, "available": payload.available, "updated": ok}

    @app.post("/api/orders", response_model=OrderStateSchema, status_code=201)
    async def create_order(payload: CreateOrderRequest) -> dict[str, Any]:
        return await service.submit_order(
            pickup_x=payload.pickup.x,
            pickup_y=payload.pickup.y,
            drop_off_x=payload.drop_off.x,
            drop_off_y=payload.drop_off.y,
            priority=payload.priority,
        )

    @app.post("/api/orders/generate", response_model=list[OrderStateSchema], status_code=201)
    async def generate_orders(payload: GenerateOrdersRequest) -> list[dict[str, Any]]:
        return await service.generate_orders(count=payload.count, seed=payload.seed)

    @app.get("/api/orders", response_model=list[OrderStateSchema])
    async def list_orders() -> list[dict[str, Any]]:
        return await service.get_orders_list()

    @app.post("/api/obstacles")
    async def place_obstacle(payload: ObstacleRequest) -> dict[str, Any]:
        placed = await service.place_obstacle(payload.x, payload.y)
        if not placed:
            raise HTTPException(
                status_code=400,
                detail=f"Cannot place temporary obstacle at ({payload.x}, {payload.y}).",
            )
        return {"placed": True, "x": payload.x, "y": payload.y}

    @app.delete("/api/obstacles")
    async def remove_obstacle(x: int, y: int) -> dict[str, Any]:
        removed = await service.remove_obstacle(x, y)
        if not removed:
            raise HTTPException(
                status_code=404,
                detail=f"No temporary obstacle present at ({x}, {y}).",
            )
        return {"removed": True, "x": x, "y": y}

    @app.get("/api/metrics", response_model=PerformanceMetricsSchema)
    async def get_metrics() -> dict[str, Any]:
        return await service.get_metrics_dict()

    @app.websocket("/ws/simulation")
    async def simulation_websocket(websocket: WebSocket) -> None:
        await service.register_client(websocket)
        try:
            while True:
                msg = await websocket.receive_json()
                action = msg.get("action") if isinstance(msg, dict) else None
                if action == "ping":
                    await websocket.send_json({"type": "pong"})
                elif action == "pause":
                    await service.pause()
                elif action == "resume":
                    await service.resume()
                elif action == "step":
                    steps = int(msg.get("steps", 1))
                    await service.step_n(steps)
        except WebSocketDisconnect:
            service.unregister_client(websocket)
        except Exception:
            service.unregister_client(websocket)

    return app


app = create_app()
