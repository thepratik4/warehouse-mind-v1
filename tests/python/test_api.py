"""End-to-end REST & WebSocket integration tests for the FastAPI backend."""

from __future__ import annotations

import time

from fastapi.testclient import TestClient

from backend.app.main import create_app


def test_rest_lifecycle_robots_orders_and_metrics() -> None:
    app = create_app(initial_speed_hz=20.0)
    with TestClient(app) as client:
        health = client.get("/health")
        assert health.status_code == 200
        assert health.json()["engine"] == "warehousemind_py"

        # Load a compact warehouse with P, D, C stations
        load_resp = client.post(
            "/api/warehouse/load",
            json={
                "ascii_lines": [
                    "########",
                    "#C.P..D#",
                    "#......#",
                    "########",
                ]
            },
        )
        assert load_resp.status_code == 200
        wh = load_resp.json()["warehouse"]
        assert wh["width"] == 8
        assert wh["height"] == 4

        # Spawn robot
        robot_resp = client.post(
            "/api/robots",
            json={"x": 2, "y": 2, "movement_speed": 1.0, "initial_battery": 100.0},
        )
        assert robot_resp.status_code == 201
        assert robot_resp.json()["id"] == 1

        # Invalid spawn returns clean 400 error
        bad_spawn = client.post("/api/robots", json={"x": 0, "y": 0})
        assert bad_spawn.status_code == 400
        assert "detail" in bad_spawn.json()

        # Submit order
        order_resp = client.post(
            "/api/orders",
            json={
                "pickup": {"x": 3, "y": 1},
                "drop_off": {"x": 6, "y": 1},
                "priority": "High",
            },
        )
        assert order_resp.status_code == 201
        assert order_resp.json()["priority"] == "High"

        # Invalid order returns clean 400 error
        bad_order = client.post(
            "/api/orders",
            json={
                "pickup": {"x": 0, "y": 0},
                "drop_off": {"x": 6, "y": 1},
                "priority": "Normal",
            },
        )
        assert bad_order.status_code == 400

        # Step simulation by 15 timesteps via C++ engine
        step_resp = client.post("/api/simulation/step", json={"steps": 15})
        assert step_resp.status_code == 200
        state = step_resp.json()
        assert state["timestep"] == 15
        assert state["orders"][0]["status"] == "Completed"
        assert state["robots"][0]["position"] == {"x": 6, "y": 1}

        metrics_resp = client.get("/api/metrics")
        assert metrics_resp.status_code == 200
        metrics = metrics_resp.json()
        assert metrics["scheduler"]["orders_created"] == 1
        assert metrics["scheduler"]["orders_completed"] == 1
        assert metrics["simulation"]["total_collisions"] == 0

        # Reset simulation
        reset_resp = client.post("/api/simulation/reset")
        assert reset_resp.status_code == 200
        assert reset_resp.json()["timestep"] == 0
        assert reset_resp.json()["robots"] == []
        assert reset_resp.json()["orders"] == []


def test_background_execution_speed_pause_resume_and_websocket() -> None:
    app = create_app(initial_speed_hz=30.0)
    with TestClient(app) as client:
        # Configure 30x30 default warehouse, spawn 2 robots, generate 3 orders
        create_resp = client.post("/api/simulation/create", json={"speed_hz": 40.0})
        assert create_resp.status_code == 200

        assert client.post("/api/robots", json={"x": 3, "y": 3}).status_code == 201
        assert client.post("/api/robots", json={"x": 12, "y": 3}).status_code == 201
        gen_resp = client.post("/api/orders/generate", json={"count": 3, "seed": 7})
        assert gen_resp.status_code == 201
        assert len(gen_resp.json()) == 3

        with client.websocket_connect("/ws/simulation") as ws:
            initial_msg = ws.receive_json()
            assert initial_msg["type"] == "snapshot"
            assert initial_msg["data"]["timestep"] == 0

            # Start background loop and verify real-time WebSocket step updates arrive
            start_resp = client.post("/api/simulation/start", json={"speed_hz": 50.0})
            assert start_resp.status_code == 200
            assert start_resp.json()["run_state"] == "Running"

            received_step = False
            deadline = time.monotonic() + 3.0
            while time.monotonic() < deadline:
                msg = ws.receive_json()
                if msg["type"] == "step" and msg["data"]["timestep"] >= 1:
                    received_step = True
                    break
            assert received_step

            # Pause and check state remains responsive
            pause_resp = client.post("/api/simulation/pause")
            assert pause_resp.status_code == 200
            assert pause_resp.json()["run_state"] == "Paused"

            # Verify speed endpoint updates dynamically
            speed_resp = client.post("/api/simulation/speed", json={"speed_hz": 10.0})
            assert speed_resp.status_code == 200
            assert speed_resp.json()["speed_hz"] == 10.0

            # Ping over WebSocket
            ws.send_json({"action": "ping"})
            got_pong = False
            for _ in range(5):
                reply = ws.receive_json()
                if reply.get("type") == "pong":
                    got_pong = True
                    break
            assert got_pong


def test_advanced_navigation_controls_scenarios_and_events() -> None:
    app = create_app(initial_speed_hz=20.0)
    with TestClient(app) as client:
        scenarios = client.get("/api/scenarios")
        assert scenarios.status_code == 200
        assert "bottleneck_crossroads" in scenarios.json()["scenarios"]

        load_resp = client.post(
            "/api/simulation/scenario", json={"scenario_name": "bottleneck_crossroads"}
        )
        assert load_resp.status_code == 200
        assert load_resp.json()["active_scenario"] == "bottleneck_crossroads"

        # Adjust fleet size, robot speed, arrival rate, emergency order, aisle disable, block charger
        assert client.post("/api/robots/fleet-size", json={"target_count": 10}).status_code == 200
        assert client.post("/api/robots/speed", json={"movement_speed": 1.0}).status_code == 200
        assert (
            client.post("/api/orders/arrival-rate", json={"orders_per_step": 0.5}).status_code == 200
        )
        em_resp = client.post("/api/orders/emergency")
        assert em_resp.status_code == 201
        assert em_resp.json()["priority"] == "Critical"

        assert client.post("/api/aisles/disable", json={"row_y": 6}).status_code == 200
        assert client.post("/api/obstacles/random", json={"count": 2, "seed": 5}).status_code == 200
        assert client.post("/api/charging/block", json={}).status_code == 200

        step_resp = client.post("/api/simulation/step", json={"steps": 10})
        assert step_resp.status_code == 200
        data = step_resp.json()
        assert data["metrics"]["simulation"]["total_collisions"] == 0
        assert len(data["recent_events"]) > 0

        assert client.post("/api/charging/unblock").status_code == 200
        assert client.post("/api/aisles/enable", json={"row_y": 6}).status_code == 200
        assert client.delete("/api/obstacles/all").status_code == 200

