#include "warehousemind/engine/SimulationController.hpp"

#include <chrono>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace warehousemind;

struct BenchmarkResult {
    std::string label;
    std::size_t fleetSize{0};
    std::size_t steps{0};
    std::size_t ordersCreated{0};
    std::size_t ordersCompleted{0};
    double avgCompletionTime{0.0};
    double robotUtilizationPct{0.0};
    double avgDistance{0.0};
    std::uint64_t waitEvents{0};
    std::uint64_t replanEvents{0};
    std::uint64_t obstacleDetections{0};
    std::uint64_t congestionEvents{0};
    std::uint64_t deadlocksResolved{0};
    std::uint64_t collisions{0};
    double wallTimeMs{0.0};
};

std::filesystem::path resolveMapPath() {
    const std::filesystem::path rel = std::filesystem::path("config") / "warehouse_30x30.map";
    if (std::filesystem::exists(rel)) {
        return rel;
    }
#ifdef WAREHOUSEMIND_SOURCE_DIR
    const std::filesystem::path src =
        std::filesystem::path(WAREHOUSEMIND_SOURCE_DIR) / "config" / "warehouse_30x30.map";
    if (std::filesystem::exists(src)) {
        return src;
    }
#endif
    return rel;
}

BenchmarkResult runFleetScaleBenchmark(
    const std::string& label,
    const std::filesystem::path& mapPath,
    std::size_t fleetSize,
    std::size_t totalOrders,
    std::size_t maxSteps,
    bool congestionAware) {
    core::SimulationConfig simCfg;
    simCfg.enableCongestionAwareRouting = congestionAware;

    auto controller = engine::SimulationController::fromMapFile(mapPath, simCfg);
    controller->setFleetSize(fleetSize);
    controller->generateOrders(totalOrders, 4242);

    const auto t0 = std::chrono::steady_clock::now();
    std::size_t executedSteps = 0;
    for (std::size_t i = 0; i < maxSteps; ++i) {
        controller->step();
        ++executedSteps;
        const auto m = controller->getMetrics();
        if (m.scheduler.ordersCompleted == totalOrders) {
            break;
        }
    }
    const auto t1 = std::chrono::steady_clock::now();
    const double elapsedMs =
        std::chrono::duration<double, std::milli>(t1 - t0).count();

    const auto m = controller->getMetrics();
    return BenchmarkResult{
        label,
        fleetSize,
        executedSteps,
        m.scheduler.ordersCreated,
        m.scheduler.ordersCompleted,
        m.scheduler.averageCompletionTime,
        m.scheduler.robotUtilization * 100.0,
        m.scheduler.averageDistanceTravelled,
        m.simulation.waitEvents,
        m.simulation.replanEvents,
        m.simulation.obstacleDetections,
        m.simulation.congestionEvents,
        m.simulation.deadlocksResolved,
        m.simulation.totalCollisions(),
        elapsedMs
    };
}

BenchmarkResult runScenarioBenchmark(
    const std::string& scenarioName,
    const std::filesystem::path& mapPath,
    std::size_t steps) {
    engine::SimulationController controller;
    controller.loadScenario(scenarioName, mapPath);

    const auto t0 = std::chrono::steady_clock::now();
    controller.stepN(steps);
    const auto t1 = std::chrono::steady_clock::now();
    const double elapsedMs =
        std::chrono::duration<double, std::milli>(t1 - t0).count();

    const auto snap = controller.getFullSnapshot();
    const auto& m = snap.metrics;
    return BenchmarkResult{
        scenarioName,
        snap.robots.size(),
        steps,
        m.scheduler.ordersCreated,
        m.scheduler.ordersCompleted,
        m.scheduler.averageCompletionTime,
        m.scheduler.robotUtilization * 100.0,
        m.scheduler.averageDistanceTravelled,
        m.simulation.waitEvents,
        m.simulation.replanEvents,
        m.simulation.obstacleDetections,
        m.simulation.congestionEvents,
        m.simulation.deadlocksResolved,
        m.simulation.totalCollisions(),
        elapsedMs
    };
}

void printTable(const std::vector<BenchmarkResult>& results) {
    std::cout << std::left << std::setw(24) << "Benchmark"
              << std::right << std::setw(6) << "Fleet"
              << std::setw(7) << "Steps"
              << std::setw(10) << "Orders"
              << std::setw(10) << "AvgTime"
              << std::setw(9) << "Util%"
              << std::setw(9) << "AvgDist"
              << std::setw(7) << "Waits"
              << std::setw(8) << "Replans"
              << std::setw(7) << "CongEv"
              << std::setw(7) << "DlRes"
              << std::setw(6) << "Coll"
              << std::setw(10) << "Wall(ms)" << '\n';
    std::cout << std::string(120, '-') << '\n';

    for (const auto& r : results) {
        const std::string orderRatio =
            std::to_string(r.ordersCompleted) + "/" + std::to_string(r.ordersCreated);
        std::cout << std::left << std::setw(24) << r.label
                  << std::right << std::setw(6) << r.fleetSize
                  << std::setw(7) << r.steps
                  << std::setw(10) << orderRatio
                  << std::setw(9) << std::fixed << std::setprecision(1) << r.avgCompletionTime << "s"
                  << std::setw(8) << std::setprecision(1) << r.robotUtilizationPct << "%"
                  << std::setw(9) << std::setprecision(1) << r.avgDistance
                  << std::setw(7) << r.waitEvents
                  << std::setw(8) << r.replanEvents
                  << std::setw(7) << r.congestionEvents
                  << std::setw(7) << r.deadlocksResolved
                  << std::setw(6) << r.collisions
                  << std::setw(10) << std::setprecision(2) << r.wallTimeMs << '\n';
    }
}

} // namespace

int main() {
    const std::filesystem::path mapPath = resolveMapPath();

    std::cout << "=== WarehouseMind Reproducible Fleet & Scenario Benchmarks ===\n\n";

    std::vector<BenchmarkResult> scaleResults;
    scaleResults.push_back(runFleetScaleBenchmark("30x30_fleet_5", mapPath, 5, 12, 260, true));
    scaleResults.push_back(runFleetScaleBenchmark("30x30_fleet_10", mapPath, 10, 12, 260, true));
    scaleResults.push_back(runFleetScaleBenchmark("30x30_fleet_20", mapPath, 20, 12, 260, true));
    scaleResults.push_back(runFleetScaleBenchmark("30x30_20_no_cong", mapPath, 20, 12, 260, false));

    printTable(scaleResults);
    std::cout << '\n';

    std::vector<BenchmarkResult> scenarioResults;
    scenarioResults.push_back(runScenarioBenchmark("standard_30x30", mapPath, 120));
    scenarioResults.push_back(runScenarioBenchmark("high_density_20", mapPath, 120));
    scenarioResults.push_back(runScenarioBenchmark("bottleneck_crossroads", mapPath, 120));
    scenarioResults.push_back(runScenarioBenchmark("charging_stress", mapPath, 120));

    printTable(scenarioResults);

    return 0;
}
