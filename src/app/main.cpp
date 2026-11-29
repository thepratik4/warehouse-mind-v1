#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/ConsoleVisualizer.hpp"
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
    bool showGridEachStep = true;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--map" && i + 1 < argc) {
            mapPath = argv[++i];
        } else if (arg == "--summary-only") {
            showGridEachStep = false;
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

    // Spawn robot at (2, 2) with speed = 1.0 cell/step so it advances one cell per timestep
    const core::GridPosition startPos{2, 2};
    const core::GridPosition goalPos{26, 27};

    const auto robotIdOpt = engine.spawnRobot(startPos, /*movementSpeed=*/1.0, /*initialBattery=*/100.0);
    if (!robotIdOpt.has_value()) {
        std::cerr << "Failed to spawn robot at (" << startPos.x << ", " << startPos.y << ").\n";
        return 1;
    }

    const auto dispatch = engine.assignDestination(*robotIdOpt, goalPos);
    if (!dispatch.succeeded()) {
        std::cerr << "Failed to assign destination: " << engine::toString(dispatch.status) << '\n';
        return 1;
    }

    std::cout << "=== WarehouseMind A* Navigation & Console Visualization ===\n";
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

    // Advance simulation one timestep (one cell) at a time until arrival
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

        if (showGridEachStep) {
            std::cout << engine::ConsoleVisualizer::render(engine.warehouse(), *updatedRobot) << "\n\n";
        }
    }

    if (const auto* finalRobot = engine.findRobot(*robotIdOpt)) {
        std::cout << "Final State: Robot #" << finalRobot->id().value
                  << " at (" << finalRobot->position().x << ", " << finalRobot->position().y << ")"
                  << " | status=" << core::toString(finalRobot->status())
                  << " | battery=" << std::fixed << std::setprecision(2) << finalRobot->batteryPercentage() << "%"
                  << " | total_cells_traveled=" << finalRobot->totalCellsTraveled() << '\n';
    }

    return 0;
}
