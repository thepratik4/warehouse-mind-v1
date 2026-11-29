#pragma once

#include "warehousemind/core/SimulationEvent.hpp"
#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/SimulationEngine.hpp"
#include "warehousemind/tasks/Order.hpp"
#include "warehousemind/tasks/TaskScheduler.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace warehousemind::engine {

/**
 * @brief Execution lifecycle state for a managed simulation session.
 */
enum class SimulationRunState : std::uint8_t {
    Idle = 0,
    Running,
    Paused
};

[[nodiscard]] constexpr std::string_view toString(SimulationRunState state) noexcept {
    switch (state) {
        case SimulationRunState::Idle:
            return "Idle";
        case SimulationRunState::Running:
            return "Running";
        case SimulationRunState::Paused:
            return "Paused";
    }
    return "Unknown";
}

/**
 * @brief Complete thread-safe snapshot of a robot's current state.
 */
struct RobotStateSnapshot {
    core::RobotId id{};
    core::GridPosition position{};
    std::optional<core::GridPosition> destination{};
    double batteryPercentage{0.0};
    double movementSpeed{0.0};
    core::RobotStatus status{core::RobotStatus::Idle};
    core::TaskUrgency urgency{core::TaskUrgency::Normal};
    std::uint64_t waitingSteps{0};
    std::size_t remainingWaypoints{0};
    std::size_t totalCellsTraveled{0};
    std::size_t completedOrdersCount{0};
    bool available{true};
    std::vector<core::GridPosition> route{};
};

/**
 * @brief Snapshot of a congested cell and its smoothed traffic density.
 */
struct CongestedCellSnapshot {
    core::GridPosition position{};
    double trafficDensity{0.0};
};

/**
 * @brief Complete thread-safe snapshot of the warehouse map and station coordinates.
 */
struct WarehouseStateSnapshot {
    int width{0};
    int height{0};
    std::vector<std::string> rows{};
    std::string ascii{};
    std::vector<core::GridPosition> pickupStations{};
    std::vector<core::GridPosition> dropOffStations{};
    std::vector<core::GridPosition> chargingStations{};
    std::vector<core::GridPosition> temporaryObstacles{};
    std::vector<CongestedCellSnapshot> congestedCells{};
};

/**
 * @brief Complete thread-safe snapshot of a warehouse order.
 */
struct OrderStateSnapshot {
    tasks::OrderId id{};
    core::TaskUrgency priority{core::TaskUrgency::Normal};
    core::GridPosition pickupLocation{};
    core::GridPosition dropOffLocation{};
    std::uint64_t creationTimestep{0};
    tasks::OrderStatus status{tasks::OrderStatus::Created};
    std::optional<core::RobotId> assignedRobot{};
    std::uint32_t reassignmentCount{0};
    std::optional<std::uint64_t> completionDurationSteps{};
};

/**
 * @brief Combined multi-agent coordination and task scheduling performance metrics.
 */
struct PerformanceMetricsSnapshot {
    core::SimulationMetrics simulation{};
    tasks::SchedulerStatistics scheduler{};
};

/**
 * @brief Unified immutable snapshot of the entire WarehouseMind simulation.
 */
struct FullSimulationSnapshot {
    SimulationRunState runState{SimulationRunState::Idle};
    std::uint64_t timestep{0};
    double simulationTimeSeconds{0.0};
    double robotSpeedMultiplier{1.0};
    double orderArrivalRate{0.0};
    std::string activeScenario{"custom"};
    WarehouseStateSnapshot warehouse{};
    std::vector<RobotStateSnapshot> robots{};
    std::vector<OrderStateSnapshot> orders{};
    PerformanceMetricsSnapshot metrics{};
    std::vector<core::SimulationEvent> recentEvents{};
};

/**
 * @brief Thread-safe high-level facade managing SimulationEngine + TaskScheduler lifecycle.
 */
class SimulationController {
public:
    explicit SimulationController(
        world::WarehouseConfig warehouseConfig = world::WarehouseConfig::createEmpty(20, 20, true),
        core::SimulationConfig simConfig = {},
        core::BatteryModel batteryModel = {},
        tasks::SchedulerConfig schedulerConfig = {});

    [[nodiscard]] static std::unique_ptr<SimulationController> fromMapFile(
        const std::filesystem::path& path,
        core::SimulationConfig simConfig = {},
        core::BatteryModel batteryModel = {},
        tasks::SchedulerConfig schedulerConfig = {});

    [[nodiscard]] static std::unique_ptr<SimulationController> fromAsciiLines(
        const std::vector<std::string>& lines,
        core::SimulationConfig simConfig = {},
        core::BatteryModel batteryModel = {},
        tasks::SchedulerConfig schedulerConfig = {});

    void loadWarehouseConfig(const world::WarehouseConfig& config);
    void loadWarehouseFromFile(const std::filesystem::path& path);
    void loadWarehouseFromAscii(const std::vector<std::string>& lines);

    /**
     * @brief Loads a built-in configurable scenario:
     *        "standard_30x30", "high_density_20", "bottleneck_crossroads", or "charging_stress".
     */
    void loadScenario(
        const std::string& scenarioName,
        const std::filesystem::path& defaultMapPath = {});

    [[nodiscard]] static std::vector<std::string> availableScenarios();

    core::RobotId spawnRobot(
        const core::GridPosition& position,
        double movementSpeed = 1.0,
        double initialBatteryPercentage = 100.0);

    bool setRobotAvailable(core::RobotId robotId, bool available);
    bool setRobotSpeed(core::RobotId robotId, double movementSpeed);
    void setAllRobotsSpeed(double movementSpeed);
    std::size_t setFleetSize(std::size_t targetCount);

    bool placeTemporaryObstacle(const core::GridPosition& position);
    bool removeTemporaryObstacle(const core::GridPosition& position);
    std::size_t spawnRandomTemporaryObstacles(std::size_t count, std::uint32_t seed = 42);
    std::size_t clearTemporaryObstacles();

    std::size_t disableAisleRow(int rowY);
    std::size_t enableAisleRow(int rowY);

    std::optional<core::GridPosition> blockChargingStation(
        std::optional<core::GridPosition> position = std::nullopt);
    std::size_t unblockChargingStations();

    tasks::OrderId createOrder(
        const core::GridPosition& pickupLocation,
        const core::GridPosition& dropOffLocation,
        core::TaskUrgency priority = core::TaskUrgency::Normal);

    bool enqueueOrder(tasks::OrderId orderId);

    tasks::OrderId submitOrder(
        const core::GridPosition& pickupLocation,
        const core::GridPosition& dropOffLocation,
        core::TaskUrgency priority = core::TaskUrgency::Normal);

    tasks::OrderId spawnEmergencyOrder(std::uint32_t seed = 101);
    std::vector<tasks::OrderId> generateOrders(std::size_t count, std::uint32_t seed = 42);
    void setOrderArrivalRate(double ordersPerStep);

    void start();
    void pause();
    void resume();
    void reset();

    StepSummary step();
    std::vector<StepSummary> stepN(std::size_t steps);

    [[nodiscard]] SimulationRunState runState() const;
    [[nodiscard]] std::uint64_t currentTimestep() const;
    [[nodiscard]] double currentTimeSeconds() const;
    [[nodiscard]] std::vector<RobotStateSnapshot> getRobotStates() const;
    [[nodiscard]] WarehouseStateSnapshot getWarehouseState() const;
    [[nodiscard]] std::vector<OrderStateSnapshot> getOrders() const;
    [[nodiscard]] PerformanceMetricsSnapshot getMetrics() const;
    [[nodiscard]] std::vector<core::SimulationEvent> getEvents(std::size_t limit = 80) const;
    [[nodiscard]] FullSimulationSnapshot getFullSnapshot() const;

private:
    void rebuildLocked();
    void validateOrderLocationsLocked(
        const core::GridPosition& pickup,
        const core::GridPosition& dropOff) const;
    std::vector<tasks::OrderId> generateOrdersLocked(
        std::size_t count,
        std::uint32_t seed,
        std::optional<core::TaskUrgency> fixedPriority = std::nullopt);
    void processAutoOrderArrivalsLocked();
    [[nodiscard]] std::vector<RobotStateSnapshot> buildRobotStatesLocked() const;
    [[nodiscard]] WarehouseStateSnapshot buildWarehouseStateLocked() const;
    [[nodiscard]] std::vector<OrderStateSnapshot> buildOrdersLocked() const;
    [[nodiscard]] PerformanceMetricsSnapshot buildMetricsLocked() const;

    mutable std::mutex mutex_{};
    world::WarehouseConfig initialWarehouseConfig_{};
    core::SimulationConfig simConfig_{};
    core::BatteryModel batteryModel_{};
    tasks::SchedulerConfig schedulerConfig_{};

    std::unique_ptr<SimulationEngine> engine_{};
    std::unique_ptr<tasks::TaskScheduler> scheduler_{};
    SimulationRunState runState_{SimulationRunState::Idle};

    std::string activeScenario_{"custom"};
    double fleetSpeed_{1.0};
    double orderArrivalRatePerStep_{0.0};
    double orderArrivalAccumulator_{0.0};
    std::uint32_t autoOrderSeed_{1000};
    std::vector<core::GridPosition> blockedChargers_{};
};

} // namespace warehousemind::engine
