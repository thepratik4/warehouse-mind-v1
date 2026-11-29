"""Integration tests directly exercising the C++ warehousemind_py bindings."""

from __future__ import annotations

import pytest

from backend.app.engine_loader import default_map_path, load_warehousemind_module

wm = load_warehousemind_module()


def test_create_load_spawn_orders_and_step_lifecycle() -> None:
    controller = wm.SimulationController.from_ascii_lines(
        [
            "########",
            "#C.P..D#",
            "#......#",
            "########",
        ]
    )
    assert controller.run_state() == wm.SimulationRunState.Idle
    assert controller.current_timestep() == 0

    wh = controller.get_warehouse_state()
    assert wh.width == 8
    assert wh.height == 4
    assert len(wh.pickup_stations) == 1
    assert len(wh.drop_off_stations) == 1
    assert len(wh.charging_stations) == 1

    r1 = controller.spawn_robot(wm.GridPosition(2, 2), 1.0, 100.0)
    assert r1.value == 1

    # Invalid spawns throw ValueError (mapped from C++ std::invalid_argument)
    with pytest.raises(ValueError):
        controller.spawn_robot(wm.GridPosition(0, 0))
    with pytest.raises(ValueError):
        controller.spawn_robot(wm.GridPosition(2, 2))

    order_id = controller.submit_order(
        wm.GridPosition(3, 1), wm.GridPosition(6, 1), wm.TaskUrgency.Critical
    )
    assert order_id.is_valid()

    controller.start()
    assert controller.run_state() == wm.SimulationRunState.Running

    controller.pause()
    assert controller.run_state() == wm.SimulationRunState.Paused

    controller.resume()
    assert controller.run_state() == wm.SimulationRunState.Running

    controller.step_n(15)
    assert controller.current_timestep() == 15

    orders = controller.get_orders()
    assert len(orders) == 1
    assert orders[0].status == wm.OrderStatus.Completed

    robots = controller.get_robot_states()
    assert len(robots) == 1
    assert robots[0].position == wm.GridPosition(6, 1)
    assert robots[0].completed_orders_count == 1
    assert robots[0].total_cells_traveled > 0

    metrics = controller.get_metrics()
    assert metrics.scheduler.orders_created == 1
    assert metrics.scheduler.orders_completed == 1
    assert metrics.simulation.total_collisions() == 0

    controller.reset()
    assert controller.current_timestep() == 0
    assert controller.run_state() == wm.SimulationRunState.Idle
    assert len(controller.get_robot_states()) == 0
    assert len(controller.get_orders()) == 0


def test_load_30x30_map_and_generate_orders() -> None:
    controller = wm.SimulationController.from_map_file(default_map_path())
    wh = controller.get_warehouse_state()
    assert wh.width == 30
    assert wh.height == 30

    controller.spawn_robot(wm.GridPosition(3, 3), 1.0, 100.0)
    controller.spawn_robot(wm.GridPosition(12, 3), 1.0, 100.0)

    generated = controller.generate_orders(4, seed=99)
    assert len(generated) == 4
    assert len(controller.get_orders()) == 4

    controller.step_n(20)
    snap = controller.get_full_snapshot()
    assert snap.timestep == 20
    assert len(snap.robots) == 2
    assert snap.metrics.simulation.total_steps == 20
    assert snap.metrics.simulation.total_collisions() == 0
