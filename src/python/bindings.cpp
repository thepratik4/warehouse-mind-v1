#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>

#include "warehousemind/core/SimulationEvent.hpp"
#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/ISimulationObserver.hpp"
#include "warehousemind/engine/SimulationController.hpp"
#include "warehousemind/tasks/Order.hpp"
#include "warehousemind/tasks/TaskScheduler.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <string>
#include <vector>

namespace py = pybind11;

PYBIND11_MODULE(warehousemind_py, m) {
    using namespace warehousemind::core;
    using namespace warehousemind::engine;
    using namespace warehousemind::tasks;
    using namespace warehousemind::world;

    m.doc() = "Python bindings for the WarehouseMind C++20 autonomous warehouse simulation engine";

    // Strong IDs & geometry
    py::class_<RobotId>(m, "RobotId")
        .def(py::init<>())
        .def(py::init<std::uint32_t>(), py::arg("value"))
        .def_readwrite("value", &RobotId::value)
        .def("is_valid", &RobotId::isValid)
        .def("__repr__", [](const RobotId& id) {
            return "RobotId(" + std::to_string(id.value) + ")";
        });

    py::class_<OrderId>(m, "OrderId")
        .def(py::init<>())
        .def(py::init<std::uint32_t>(), py::arg("value"))
        .def_readwrite("value", &OrderId::value)
        .def("is_valid", &OrderId::isValid)
        .def("__repr__", [](const OrderId& id) {
            return "OrderId(" + std::to_string(id.value) + ")";
        });

    py::class_<GridPosition>(m, "GridPosition")
        .def(py::init<>())
        .def(py::init<int, int>(), py::arg("x"), py::arg("y"))
        .def_readwrite("x", &GridPosition::x)
        .def_readwrite("y", &GridPosition::y)
        .def("manhattan_distance", &GridPosition::manhattanDistance, py::arg("other"))
        .def("__eq__", [](const GridPosition& a, const GridPosition& b) { return a == b; })
        .def("__repr__", [](const GridPosition& p) {
            return "GridPosition(x=" + std::to_string(p.x) + ", y=" + std::to_string(p.y) + ")";
        });

    py::class_<GridDimensions>(m, "GridDimensions")
        .def(py::init<>())
        .def(py::init<int, int>(), py::arg("width"), py::arg("height"))
        .def_readwrite("width", &GridDimensions::width)
        .def_readwrite("height", &GridDimensions::height)
        .def("is_valid", &GridDimensions::isValid);

    // Enums
    py::enum_<CellType>(m, "CellType")
        .value("Empty", CellType::Empty)
        .value("Shelf", CellType::Shelf)
        .value("Wall", CellType::Wall)
        .value("PickupStation", CellType::PickupStation)
        .value("DropOffStation", CellType::DropOffStation)
        .value("ChargingStation", CellType::ChargingStation)
        .value("TemporaryObstacle", CellType::TemporaryObstacle);

    py::enum_<RobotStatus>(m, "RobotStatus")
        .value("Idle", RobotStatus::Idle)
        .value("Moving", RobotStatus::Moving)
        .value("Waiting", RobotStatus::Waiting)
        .value("Charging", RobotStatus::Charging)
        .value("Blocked", RobotStatus::Blocked)
        .value("OutOfBattery", RobotStatus::OutOfBattery);

    py::enum_<TaskUrgency>(m, "TaskUrgency")
        .value("Low", TaskUrgency::Low)
        .value("Normal", TaskUrgency::Normal)
        .value("High", TaskUrgency::High)
        .value("Critical", TaskUrgency::Critical);

    py::enum_<OrderStatus>(m, "OrderStatus")
        .value("Created", OrderStatus::Created)
        .value("Queued", OrderStatus::Queued)
        .value("Assigned", OrderStatus::Assigned)
        .value("Picking", OrderStatus::Picking)
        .value("Delivering", OrderStatus::Delivering)
        .value("Completed", OrderStatus::Completed);

    py::enum_<SimulationRunState>(m, "SimulationRunState")
        .value("Idle", SimulationRunState::Idle)
        .value("Running", SimulationRunState::Running)
        .value("Paused", SimulationRunState::Paused);

    py::enum_<SimulationEventType>(m, "SimulationEventType")
        .value("RobotSpawned", SimulationEventType::RobotSpawned)
        .value("ObstaclePlaced", SimulationEventType::ObstaclePlaced)
        .value("ObstacleRemoved", SimulationEventType::ObstacleRemoved)
        .value("ObstacleDetected", SimulationEventType::ObstacleDetected)
        .value("RouteRecalculated", SimulationEventType::RouteRecalculated)
        .value("CongestionDetected", SimulationEventType::CongestionDetected)
        .value("IntersectionArbitrated", SimulationEventType::IntersectionArbitrated)
        .value("DeadlockDetected", SimulationEventType::DeadlockDetected)
        .value("DeadlockResolved", SimulationEventType::DeadlockResolved)
        .value("OrderCreated", SimulationEventType::OrderCreated)
        .value("OrderAssigned", SimulationEventType::OrderAssigned)
        .value("OrderPickedUp", SimulationEventType::OrderPickedUp)
        .value("OrderCompleted", SimulationEventType::OrderCompleted)
        .value("OrderReassigned", SimulationEventType::OrderReassigned)
        .value("ChargingStarted", SimulationEventType::ChargingStarted)
        .value("ChargingCompleted", SimulationEventType::ChargingCompleted)
        .value("ChargingStationBlocked", SimulationEventType::ChargingStationBlocked);

    // Config structs
    py::class_<BatteryModel>(m, "BatteryModel")
        .def(py::init<>())
        .def_readwrite("drain_per_cell", &BatteryModel::drainPerCell)
        .def_readwrite("idle_drain_per_second", &BatteryModel::idleDrainPerSecond)
        .def_readwrite("charge_rate_per_second", &BatteryModel::chargeRatePerSecond)
        .def_readwrite("low_battery_threshold", &BatteryModel::lowBatteryThreshold);

    py::class_<SimulationConfig>(m, "SimulationConfig")
        .def(py::init<>())
        .def_readwrite("timestep_seconds", &SimulationConfig::timestepSeconds)
        .def_readwrite("enable_auto_replan", &SimulationConfig::enableAutoReplan)
        .def_readwrite("allow_charging_at_station", &SimulationConfig::allowChargingAtStation)
        .def_readwrite("enable_space_time_coordination", &SimulationConfig::enableSpaceTimeCoordination)
        .def_readwrite("deadlock_wait_threshold", &SimulationConfig::deadlockWaitThreshold)
        .def_readwrite("enable_congestion_aware_routing", &SimulationConfig::enableCongestionAwareRouting)
        .def_readwrite("congestion_penalty_weight", &SimulationConfig::congestionPenaltyWeight)
        .def_readwrite("congestion_alert_threshold", &SimulationConfig::congestionAlertThreshold)
        .def_readwrite("enable_intersection_priority", &SimulationConfig::enableIntersectionPriority)
        .def_readwrite("obstacle_lookahead_steps", &SimulationConfig::obstacleLookaheadSteps);

    py::class_<SchedulerConfig>(m, "SchedulerConfig")
        .def(py::init<>())
        .def_readwrite("battery_safety_reserve_percent", &SchedulerConfig::batterySafetyReservePercent)
        .def_readwrite("proactive_charge_threshold_percent", &SchedulerConfig::proactiveChargeThresholdPercent)
        .def_readwrite("charge_target_percent", &SchedulerConfig::chargeTargetPercent)
        .def_readwrite("workload_penalty_per_order", &SchedulerConfig::workloadPenaltyPerOrder)
        .def_readwrite("battery_penalty_weight", &SchedulerConfig::batteryPenaltyWeight)
        .def_readwrite("blocked_reassign_threshold", &SchedulerConfig::blockedReassignThreshold);

    py::class_<WarehouseConfig>(m, "WarehouseConfig")
        .def(py::init<>())
        .def_readwrite("dimensions", &WarehouseConfig::dimensions)
        .def_readwrite("cells", &WarehouseConfig::cells)
        .def("is_valid", &WarehouseConfig::isValid)
        .def_static("create_empty", &WarehouseConfig::createEmpty,
                    py::arg("width"), py::arg("height"), py::arg("with_border_walls") = true)
        .def_static("from_ascii_lines", [](const std::vector<std::string>& lines) {
            std::string error;
            auto cfg = WarehouseConfig::fromAsciiLines(lines, &error);
            if (!cfg.has_value()) {
                throw std::invalid_argument(error);
            }
            return *cfg;
        }, py::arg("lines"))
        .def_static("from_file", [](const std::filesystem::path& path) {
            std::string error;
            auto cfg = WarehouseConfig::fromFile(path, &error);
            if (!cfg.has_value()) {
                throw std::runtime_error(error);
            }
            return *cfg;
        }, py::arg("path"));

    // Snapshots & metrics
    py::class_<SimulationMetrics>(m, "SimulationMetrics")
        .def_readonly("total_steps", &SimulationMetrics::totalSteps)
        .def_readonly("vertex_collisions", &SimulationMetrics::vertexCollisions)
        .def_readonly("edge_swap_collisions", &SimulationMetrics::edgeSwapCollisions)
        .def_readonly("wait_events", &SimulationMetrics::waitEvents)
        .def_readonly("replan_events", &SimulationMetrics::replanEvents)
        .def_readonly("deadlocks_detected", &SimulationMetrics::deadlocksDetected)
        .def_readonly("deadlocks_resolved", &SimulationMetrics::deadlocksResolved)
        .def_readonly("max_waiting_duration", &SimulationMetrics::maxWaitingDuration)
        .def_readonly("obstacle_detections", &SimulationMetrics::obstacleDetections)
        .def_readonly("congestion_events", &SimulationMetrics::congestionEvents)
        .def_readonly("intersection_arbitrations", &SimulationMetrics::intersectionArbitrations)
        .def_readonly("active_congested_cells", &SimulationMetrics::activeCongestedCells)
        .def("total_collisions", &SimulationMetrics::totalCollisions);

    py::class_<SchedulerStatistics>(m, "SchedulerStatistics")
        .def_readonly("orders_created", &SchedulerStatistics::ordersCreated)
        .def_readonly("orders_completed", &SchedulerStatistics::ordersCompleted)
        .def_readonly("average_completion_time", &SchedulerStatistics::averageCompletionTime)
        .def_readonly("robot_utilization", &SchedulerStatistics::robotUtilization)
        .def_readonly("average_distance_travelled", &SchedulerStatistics::averageDistanceTravelled)
        .def_readonly("unassigned_orders", &SchedulerStatistics::unassignedOrders)
        .def_readonly("orders_reassigned", &SchedulerStatistics::ordersReassigned)
        .def_readonly("charging_dispatches", &SchedulerStatistics::chargingDispatches);

    py::class_<SimulationEvent>(m, "SimulationEvent")
        .def_readonly("id", &SimulationEvent::id)
        .def_readonly("timestep", &SimulationEvent::timestep)
        .def_readonly("type", &SimulationEvent::type)
        .def_readonly("robot_id", &SimulationEvent::robotId)
        .def_readonly("order_id", &SimulationEvent::orderId)
        .def_readonly("position", &SimulationEvent::position)
        .def_readonly("message", &SimulationEvent::message);

    py::class_<CongestedCellSnapshot>(m, "CongestedCellSnapshot")
        .def_readonly("position", &CongestedCellSnapshot::position)
        .def_readonly("traffic_density", &CongestedCellSnapshot::trafficDensity);

    py::class_<RobotSnapshot>(m, "RobotSnapshot")
        .def_readonly("id", &RobotSnapshot::id)
        .def_readonly("position", &RobotSnapshot::position)
        .def_readonly("destination", &RobotSnapshot::destination)
        .def_readonly("battery_percentage", &RobotSnapshot::batteryPercentage)
        .def_readonly("movement_speed", &RobotSnapshot::movementSpeed)
        .def_readonly("status", &RobotSnapshot::status)
        .def_readonly("urgency", &RobotSnapshot::urgency)
        .def_readonly("waiting_steps", &RobotSnapshot::waitingSteps)
        .def_readonly("remaining_waypoints", &RobotSnapshot::remainingWaypoints);

    py::class_<StepSummary>(m, "StepSummary")
        .def_readonly("timestep", &StepSummary::timestep)
        .def_readonly("simulation_time_seconds", &StepSummary::simulationTimeSeconds)
        .def_readonly("robots", &StepSummary::robots)
        .def_readonly("metrics", &StepSummary::metrics);

    py::class_<RobotStateSnapshot>(m, "RobotStateSnapshot")
        .def_readonly("id", &RobotStateSnapshot::id)
        .def_readonly("position", &RobotStateSnapshot::position)
        .def_readonly("destination", &RobotStateSnapshot::destination)
        .def_readonly("battery_percentage", &RobotStateSnapshot::batteryPercentage)
        .def_readonly("movement_speed", &RobotStateSnapshot::movementSpeed)
        .def_readonly("status", &RobotStateSnapshot::status)
        .def_readonly("urgency", &RobotStateSnapshot::urgency)
        .def_readonly("waiting_steps", &RobotStateSnapshot::waitingSteps)
        .def_readonly("remaining_waypoints", &RobotStateSnapshot::remainingWaypoints)
        .def_readonly("total_cells_traveled", &RobotStateSnapshot::totalCellsTraveled)
        .def_readonly("completed_orders_count", &RobotStateSnapshot::completedOrdersCount)
        .def_readonly("available", &RobotStateSnapshot::available)
        .def_readonly("route", &RobotStateSnapshot::route);

    py::class_<WarehouseStateSnapshot>(m, "WarehouseStateSnapshot")
        .def_readonly("width", &WarehouseStateSnapshot::width)
        .def_readonly("height", &WarehouseStateSnapshot::height)
        .def_readonly("rows", &WarehouseStateSnapshot::rows)
        .def_readonly("ascii", &WarehouseStateSnapshot::ascii)
        .def_readonly("pickup_stations", &WarehouseStateSnapshot::pickupStations)
        .def_readonly("drop_off_stations", &WarehouseStateSnapshot::dropOffStations)
        .def_readonly("charging_stations", &WarehouseStateSnapshot::chargingStations)
        .def_readonly("temporary_obstacles", &WarehouseStateSnapshot::temporaryObstacles)
        .def_readonly("congested_cells", &WarehouseStateSnapshot::congestedCells);

    py::class_<OrderStateSnapshot>(m, "OrderStateSnapshot")
        .def_readonly("id", &OrderStateSnapshot::id)
        .def_readonly("priority", &OrderStateSnapshot::priority)
        .def_readonly("pickup_location", &OrderStateSnapshot::pickupLocation)
        .def_readonly("drop_off_location", &OrderStateSnapshot::dropOffLocation)
        .def_readonly("creation_timestep", &OrderStateSnapshot::creationTimestep)
        .def_readonly("status", &OrderStateSnapshot::status)
        .def_readonly("assigned_robot", &OrderStateSnapshot::assignedRobot)
        .def_readonly("reassignment_count", &OrderStateSnapshot::reassignmentCount)
        .def_readonly("completion_duration_steps", &OrderStateSnapshot::completionDurationSteps);

    py::class_<PerformanceMetricsSnapshot>(m, "PerformanceMetricsSnapshot")
        .def_readonly("simulation", &PerformanceMetricsSnapshot::simulation)
        .def_readonly("scheduler", &PerformanceMetricsSnapshot::scheduler);

    py::class_<FullSimulationSnapshot>(m, "FullSimulationSnapshot")
        .def_readonly("run_state", &FullSimulationSnapshot::runState)
        .def_readonly("timestep", &FullSimulationSnapshot::timestep)
        .def_readonly("simulation_time_seconds", &FullSimulationSnapshot::simulationTimeSeconds)
        .def_readonly("robot_speed_multiplier", &FullSimulationSnapshot::robotSpeedMultiplier)
        .def_readonly("order_arrival_rate", &FullSimulationSnapshot::orderArrivalRate)
        .def_readonly("active_scenario", &FullSimulationSnapshot::activeScenario)
        .def_readonly("warehouse", &FullSimulationSnapshot::warehouse)
        .def_readonly("robots", &FullSimulationSnapshot::robots)
        .def_readonly("orders", &FullSimulationSnapshot::orders)
        .def_readonly("metrics", &FullSimulationSnapshot::metrics)
        .def_readonly("recent_events", &FullSimulationSnapshot::recentEvents);

    // Main C++ SimulationController facade
    py::class_<SimulationController>(m, "SimulationController")
        .def(py::init<WarehouseConfig, SimulationConfig, BatteryModel, SchedulerConfig>(),
             py::arg("warehouse_config") = WarehouseConfig::createEmpty(20, 20, true),
             py::arg("sim_config") = SimulationConfig{},
             py::arg("battery_model") = BatteryModel{},
             py::arg("scheduler_config") = SchedulerConfig{})
        .def_static("from_map_file", &SimulationController::fromMapFile,
                    py::arg("path"),
                    py::arg("sim_config") = SimulationConfig{},
                    py::arg("battery_model") = BatteryModel{},
                    py::arg("scheduler_config") = SchedulerConfig{})
        .def_static("from_ascii_lines", &SimulationController::fromAsciiLines,
                    py::arg("lines"),
                    py::arg("sim_config") = SimulationConfig{},
                    py::arg("battery_model") = BatteryModel{},
                    py::arg("scheduler_config") = SchedulerConfig{})
        .def_static("available_scenarios", &SimulationController::availableScenarios)
        .def("load_warehouse_config", &SimulationController::loadWarehouseConfig,
             py::arg("config"))
        .def("load_warehouse_from_file", &SimulationController::loadWarehouseFromFile,
             py::arg("path"))
        .def("load_warehouse_from_ascii", &SimulationController::loadWarehouseFromAscii,
             py::arg("lines"))
        .def("load_scenario", &SimulationController::loadScenario,
             py::arg("scenario_name"),
             py::arg("default_map_path") = std::filesystem::path{})
        .def("spawn_robot", &SimulationController::spawnRobot,
             py::arg("position"),
             py::arg("movement_speed") = 1.0,
             py::arg("initial_battery_percentage") = 100.0)
        .def("set_robot_available", &SimulationController::setRobotAvailable,
             py::arg("robot_id"),
             py::arg("available"))
        .def("set_robot_speed", &SimulationController::setRobotSpeed,
             py::arg("robot_id"),
             py::arg("movement_speed"))
        .def("set_all_robots_speed", &SimulationController::setAllRobotsSpeed,
             py::arg("movement_speed"))
        .def("set_fleet_size", &SimulationController::setFleetSize,
             py::arg("target_count"))
        .def("place_temporary_obstacle", &SimulationController::placeTemporaryObstacle,
             py::arg("position"))
        .def("remove_temporary_obstacle", &SimulationController::removeTemporaryObstacle,
             py::arg("position"))
        .def("spawn_random_temporary_obstacles", &SimulationController::spawnRandomTemporaryObstacles,
             py::arg("count"),
             py::arg("seed") = 42)
        .def("clear_temporary_obstacles", &SimulationController::clearTemporaryObstacles)
        .def("disable_aisle_row", &SimulationController::disableAisleRow,
             py::arg("row_y"))
        .def("enable_aisle_row", &SimulationController::enableAisleRow,
             py::arg("row_y"))
        .def("block_charging_station", &SimulationController::blockChargingStation,
             py::arg("position") = std::nullopt)
        .def("unblock_charging_stations", &SimulationController::unblockChargingStations)
        .def("create_order", &SimulationController::createOrder,
             py::arg("pickup_location"),
             py::arg("drop_off_location"),
             py::arg("priority") = TaskUrgency::Normal)
        .def("enqueue_order", &SimulationController::enqueueOrder,
             py::arg("order_id"))
        .def("submit_order", &SimulationController::submitOrder,
             py::arg("pickup_location"),
             py::arg("drop_off_location"),
             py::arg("priority") = TaskUrgency::Normal)
        .def("spawn_emergency_order", &SimulationController::spawnEmergencyOrder,
             py::arg("seed") = 101)
        .def("generate_orders", &SimulationController::generateOrders,
             py::arg("count"),
             py::arg("seed") = 42)
        .def("set_order_arrival_rate", &SimulationController::setOrderArrivalRate,
             py::arg("orders_per_step"))
        .def("start", &SimulationController::start)
        .def("pause", &SimulationController::pause)
        .def("resume", &SimulationController::resume)
        .def("reset", &SimulationController::reset)
        .def("step", &SimulationController::step,
             py::call_guard<py::gil_scoped_release>())
        .def("step_n", &SimulationController::stepN,
             py::arg("steps"),
             py::call_guard<py::gil_scoped_release>())
        .def("run_state", &SimulationController::runState)
        .def("current_timestep", &SimulationController::currentTimestep)
        .def("current_time_seconds", &SimulationController::currentTimeSeconds)
        .def("get_robot_states", &SimulationController::getRobotStates,
             py::call_guard<py::gil_scoped_release>())
        .def("get_warehouse_state", &SimulationController::getWarehouseState,
             py::call_guard<py::gil_scoped_release>())
        .def("get_orders", &SimulationController::getOrders,
             py::call_guard<py::gil_scoped_release>())
        .def("get_metrics", &SimulationController::getMetrics,
             py::call_guard<py::gil_scoped_release>())
        .def("get_events", &SimulationController::getEvents,
             py::arg("limit") = 80,
             py::call_guard<py::gil_scoped_release>())
        .def("get_full_snapshot", &SimulationController::getFullSnapshot,
             py::call_guard<py::gil_scoped_release>());
}
