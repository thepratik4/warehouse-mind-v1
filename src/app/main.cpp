#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/ConsoleVisualizer.hpp"
#include "warehousemind/engine/SimulationEngine.hpp"
#include "warehousemind/navigation/AStarPathfinder.hpp"
#include "warehousemind/tasks/Order.hpp"
#include "warehousemind/tasks/TaskScheduler.hpp"
#include "warehousemind/world/Warehouse.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace warehousemind;

std::filesystem::path resolveDefaultMapPath() {
    const std::filesystem::path relativeCandidate = std::filesystem::path("config") / "warehouse_30x30.map";
    if (std::filesystem::exists(relativeCandidate)) {
        return relativeCandidate;
    }

#ifdef WAREHOUSEMIND_SOURCE_DIR
    const std::filesystem::path sourceCandidate =
        std::filesystem::path(WAREHOUSEMIND_SOURCE_DIR) / "config" / "warehouse_30x30.map";
    if (std::filesystem::exists(sourceCandidate)) {
        return sourceCandidate;
    }
#endif

    return relativeCandidate;
}

void runMultiAgentFleetSimulation(
    const world::WarehouseConfig& config,
    std::size_t robotCount) {
    world::Warehouse warehouse(config);

    std::vector<core::GridPosition> traversable;
    for (int y = 1; y < warehouse.height() - 1; ++y) {
        for (int x = 1; x < warehouse.width() - 1; ++x) {
            const core::GridPosition p{x, y};
            if (warehouse.isTraversable(p)) {
                traversable.push_back(p);
            }
        }
    }

    std::vector<core::GridPosition> reversed = traversable;
    std::reverse(reversed.begin(), reversed.end());

    engine::SimulationEngine engine(
        std::move(warehouse),
        std::make_unique<navigation::AStarPathfinder>(),
        core::SimulationConfig{});

    std::vector<engine::TaskAssignment> tasks;
    tasks.reserve(robotCount);

    for (std::size_t i = 0; i < robotCount; ++i) {
        const core::GridPosition start = traversable[i * 7];
        const core::GridPosition goal = reversed[i * 9];
        const auto idOpt = engine.spawnRobot(start, 1.0, 100.0);
        if (!idOpt.has_value()) {
            std::cerr << "Failed to spawn robot " << i << "\n";
            return;
        }
        const auto urgency = static_cast<core::TaskUrgency>(i % 4);
        tasks.push_back(engine::TaskAssignment{*idOpt, goal, urgency});
    }

    engine.dispatchTasks(tasks);
    engine.runUntilAllSettled(300);

    std::size_t arrivedCount = 0;
    for (const auto& task : tasks) {
        const auto* robot = engine.findRobot(task.robotId);
        if (robot != nullptr && robot->position() == task.destination) {
            ++arrivedCount;
        }
    }

    const auto& m = engine.metrics();
    std::cout << "  Fleet size=" << std::setw(2) << robotCount
              << " | arrived=" << arrivedCount << "/" << robotCount
              << " | steps=" << std::setw(3) << m.totalSteps
              << " | vertex_collisions=" << m.vertexCollisions
              << " | edge_swap_collisions=" << m.edgeSwapCollisions
              << " | wait_events=" << m.waitEvents
              << " | replan_events=" << m.replanEvents
              << " | deadlocks_detected=" << m.deadlocksDetected
              << " | deadlocks_resolved=" << m.deadlocksResolved
              << " | max_wait=" << m.maxWaitingDuration << '\n';
}

} // namespace

int main(int argc, char* argv[]) {
    std::filesystem::path mapPath = resolveDefaultMapPath();
    bool showGridEachStep = false;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--map" && i + 1 < argc) {
            mapPath = argv[++i];
        } else if (arg == "--step-grid") {
            showGridEachStep = true;
        }
    }

    std::string parseError;
    const auto configOpt = world::WarehouseConfig::fromFile(mapPath, &parseError);
    if (!configOpt.has_value()) {
        std::cerr << "Failed to load warehouse configuration: " << parseError << '\n';
        return 1;
    }

    world::Warehouse warehouse(*configOpt);
    core::SimulationConfig simConfig;
    simConfig.timestepSeconds = 1.0;

    engine::SimulationEngine engine(
        std::move(warehouse),
        std::make_unique<navigation::AStarPathfinder>(),
        simConfig);

    const core::GridPosition startPos{2, 2};
    const core::GridPosition goalPos{26, 27};

    const auto robotIdOpt = engine.spawnRobot(startPos, 1.0, 100.0);
    if (!robotIdOpt.has_value()) {
        std::cerr << "Failed to spawn robot at (" << startPos.x << ", " << startPos.y << ").\n";
        return 1;
    }

    const auto dispatch = engine.assignDestination(*robotIdOpt, goalPos);
    if (!dispatch.succeeded()) {
        std::cerr << "Failed to assign destination: " << engine::toString(dispatch.status) << '\n';
        return 1;
    }

    std::cout << "=== WarehouseMind Single-Robot A* Console Visualization ===\n";
    std::cout << "Map: " << mapPath.string() << " ("
              << engine.warehouse().width() << "x" << engine.warehouse().height() << ")\n";
    std::cout << "Legend: R=Robot  S=Shelf  #=Wall  .=Empty  *=Route  G=Goal\n";
    std::cout << "Robot #" << robotIdOpt->value
              << " Start=(" << startPos.x << ", " << startPos.y << ")"
              << " -> Goal=(" << goalPos.x << ", " << goalPos.y << ")"
              << " | Route Steps=" << dispatch.routeLength
              << " | Path Cost=" << std::fixed << std::setprecision(1) << dispatch.routeCost << "\n\n";

    if (const auto* initialRobot = engine.findRobot(*robotIdOpt)) {
        std::cout << "[t=  0 |   0.0s] Initial planned route:\n"
                  << engine::ConsoleVisualizer::render(engine.warehouse(), *initialRobot) << "\n\n";
    }

    constexpr std::size_t kMaxSteps = 200;
    for (std::size_t stepIdx = 0; stepIdx < kMaxSteps; ++stepIdx) {
        const auto* currentRobot = engine.findRobot(*robotIdOpt);
        if (currentRobot == nullptr || currentRobot->status() != core::RobotStatus::Moving) {
            break;
        }

        const auto summary = engine.step();
        const auto* updatedRobot = engine.findRobot(*robotIdOpt);
        if (updatedRobot == nullptr) {
            break;
        }

        std::cout << "[t=" << std::setw(3) << summary.timestep
                  << " | " << std::fixed << std::setprecision(1)
                  << std::setw(5) << summary.simulationTimeSeconds << "s] "
                  << "Robot R pos=(" << std::setw(2) << updatedRobot->position().x
                  << ", " << std::setw(2) << updatedRobot->position().y << ")"
                  << " | status=" << core::toString(updatedRobot->status())
                  << " | battery=" << std::setprecision(2) << updatedRobot->batteryPercentage() << "%"
                  << " | remaining=" << updatedRobot->remainingWaypoints() << '\n';

        if (showGridEachStep || updatedRobot->status() == core::RobotStatus::Idle) {
            std::cout << engine::ConsoleVisualizer::render(engine.warehouse(), *updatedRobot) << "\n\n";
        }
    }

    std::cout << "=== Multi-Agent Space-Time Coordination Benchmarks (30x30) ===\n";
    runMultiAgentFleetSimulation(*configOpt, 5);
    runMultiAgentFleetSimulation(*configOpt, 10);
    runMultiAgentFleetSimulation(*configOpt, 20);

    std::cout << "\n=== Autonomous Task Allocation & Continuous Order Stream (30x30) ===\n";
    {
        world::Warehouse schedWarehouse(*configOpt);
        const auto pickups = schedWarehouse.findCellsOfType(core::CellType::PickupStation);
        const auto dropOffs = schedWarehouse.findCellsOfType(core::CellType::DropOffStation);

        engine::SimulationEngine schedEngine(
            std::move(schedWarehouse),
            std::make_unique<navigation::AStarPathfinder>(),
            simConfig);

        const std::vector<core::GridPosition> fleetStarts{
            {3, 3}, {12, 3}, {22, 3}, {6, 16}, {18, 21}, {25, 26}
        };
        for (const auto& start : fleetStarts) {
            if (!schedEngine.spawnRobot(start, 1.0, 100.0).has_value()) {
                std::cerr << "Failed to spawn scheduler robot.\n";
                return 1;
            }
        }

        tasks::TaskScheduler scheduler;
        constexpr std::size_t kStreamOrders = 10;
        std::size_t submitted = 0;

        for (std::size_t tick = 0; tick < 250; ++tick) {
            if (submitted < kStreamOrders && (tick % 5 == 0)) {
                const auto pickup = pickups[(submitted * 3) % pickups.size()];
                const auto dropOff = dropOffs[(submitted * 2) % dropOffs.size()];
                const auto priority = static_cast<core::TaskUrgency>(submitted % 4);
                static_cast<void>(scheduler.submitOrder(
                    pickup, dropOff, priority, schedEngine.currentTimestep()));
                ++submitted;
            }
            scheduler.step(schedEngine);
            if (submitted == kStreamOrders &&
                scheduler.statistics(schedEngine).ordersCompleted == kStreamOrders) {
                break;
            }
        }

        const auto stats = scheduler.statistics(schedEngine);
        std::cout << std::fixed << std::setprecision(2)
                  << "  orders_created=" << stats.ordersCreated
                  << " | orders_completed=" << stats.ordersCompleted
                  << " | unassigned_orders=" << stats.unassignedOrders
                  << " | avg_completion_time=" << stats.averageCompletionTime << "s\n"
                  << "  robot_utilization=" << (stats.robotUtilization * 100.0) << "%"
                  << " | avg_distance_travelled=" << stats.averageDistanceTravelled << " cells"
                  << " | orders_reassigned=" << stats.ordersReassigned
                  << " | charging_dispatches=" << stats.chargingDispatches
                  << " | collisions=" << schedEngine.metrics().totalCollisions() << '\n';
    }

    return 0;
}
