#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/ISimulationObserver.hpp"
#include "warehousemind/engine/SimulationEngine.hpp"
#include "warehousemind/navigation/AStarPathfinder.hpp"
#include "warehousemind/world/Warehouse.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

namespace {

using namespace warehousemind;

class ConsoleStepPrinter final : public engine::ISimulationObserver {
public:
    void onStepCompleted(const engine::StepSummary& summary) override {
        for (const auto& robot : summary.robots) {
            std::cout << "[t=" << std::setw(3) << summary.timestep
                      << " | " << std::fixed << std::setprecision(1)
                      << std::setw(5) << summary.simulationTimeSeconds << "s] "
                      << "Robot #" << robot.id.value
                      << " pos=(" << std::setw(2) << robot.position.x
                      << ", " << std::setw(2) << robot.position.y << ")";

            if (robot.destination.has_value()) {
                std::cout << " -> dest=(" << robot.destination->x
                          << ", " << robot.destination->y << ")";
            }

            std::cout << " | status=" << core::toString(robot.status)
                      << " | battery=" << std::setprecision(2) << robot.batteryPercentage << "%"
                      << " | remaining_steps=" << robot.remainingWaypoints
                      << '\n';
        }
    }
};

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

} // namespace

int main(int argc, char* argv[]) {
    std::filesystem::path mapPath = resolveDefaultMapPath();
    if (argc >= 3 && std::string_view(argv[1]) == "--map") {
        mapPath = argv[2];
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

    auto printer = std::make_shared<ConsoleStepPrinter>();
    engine.addObserver(printer);

    // Spawn a single robot near the top-left charging/pickup zone and navigate to bottom-right drop-off
    const core::GridPosition startPos{2, 2};
    const core::GridPosition destination{26, 27};

    const auto robotIdOpt = engine.spawnRobot(startPos, /*movementSpeed=*/1.0, /*initialBattery=*/100.0);
    if (!robotIdOpt.has_value()) {
        std::cerr << "Failed to spawn robot at (" << startPos.x << ", " << startPos.y << ").\n";
        return 1;
    }

    const auto dispatch = engine.assignDestination(*robotIdOpt, destination);
    if (!dispatch.succeeded()) {
        std::cerr << "Failed to assign destination: " << engine::toString(dispatch.status) << '\n';
        return 1;
    }

    std::cout << "=== WarehouseMind Simulation Demo ===\n";
    std::cout << "Map: " << mapPath.string() << " ("
              << engine.warehouse().width() << "x" << engine.warehouse().height() << ")\n";
    std::cout << "Spawned Robot #" << robotIdOpt->value
              << " at (" << startPos.x << ", " << startPos.y << ")"
              << " -> Destination (" << destination.x << ", " << destination.y << ")"
              << " | Planned route length: " << dispatch.routeLength << " steps\n\n";

    std::cout << "Initial Warehouse Layout:\n"
              << engine.warehouse().toAscii({{startPos, *robotIdOpt}}) << "\n\n";

    std::cout << "Simulation Trace:\n";
    engine.runUntilAllSettled(/*maxSteps=*/200);

    const auto* robot = engine.findRobot(*robotIdOpt);
    if (robot != nullptr) {
        std::cout << "\nFinal State: Robot #" << robot->id().value
                  << " at (" << robot->position().x << ", " << robot->position().y << ")"
                  << " | status=" << core::toString(robot->status())
                  << " | battery=" << std::fixed << std::setprecision(2) << robot->batteryPercentage() << "%"
                  << " | total_cells_traveled=" << robot->totalCellsTraveled() << '\n';
    }

    return 0;
}
