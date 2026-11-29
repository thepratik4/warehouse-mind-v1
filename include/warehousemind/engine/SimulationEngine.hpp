#pragma once

#include "warehousemind/agents/Robot.hpp"
#include "warehousemind/core/SimulationEvent.hpp"
#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/ISimulationObserver.hpp"
#include "warehousemind/navigation/IPathfinder.hpp"
#include "warehousemind/navigation/ReservationTable.hpp"
#include "warehousemind/navigation/SpaceTimeAStar.hpp"
#include "warehousemind/world/Warehouse.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace warehousemind::engine {

/**
 * @brief Outcome of assigning a navigation destination to a robot.
 */
enum class DispatchStatus : std::uint8_t {
    Accepted = 0,
    RobotNotFound,
    RobotOutOfBattery,
    InvalidDestination,
    InaccessibleDestination,
    NoPathFound
};

[[nodiscard]] constexpr std::string_view toString(DispatchStatus status) noexcept {
    switch (status) {
        case DispatchStatus::Accepted:
            return "Accepted";
        case DispatchStatus::RobotNotFound:
            return "RobotNotFound";
        case DispatchStatus::RobotOutOfBattery:
            return "RobotOutOfBattery";
        case DispatchStatus::InvalidDestination:
            return "InvalidDestination";
        case DispatchStatus::InaccessibleDestination:
            return "InaccessibleDestination";
        case DispatchStatus::NoPathFound:
            return "NoPathFound";
    }
    return "Unknown";
}

/**
 * @brief Detailed response from SimulationEngine::assignDestination.
 */
struct DispatchResult {
    DispatchStatus status{DispatchStatus::RobotNotFound};
    std::size_t routeLength{0};
    double routeCost{0.0};

    [[nodiscard]] bool succeeded() const noexcept {
        return status == DispatchStatus::Accepted;
    }
};

/**
 * @brief Batch navigation assignment for coordinated multi-robot dispatch.
 */
struct TaskAssignment {
    core::RobotId robotId{};
    core::GridPosition destination{};
    core::TaskUrgency urgency{core::TaskUrgency::Normal};
    std::optional<navigation::MovementCostConfig> costConfig{std::nullopt};
};

/**
 * @brief Core discrete-timestep multi-agent simulation coordinator.
 *
 * Coordinates the Warehouse map/occupancy, space-time ReservationTable,
 * SpaceTimeAStar / IPathfinder planning, Robot kinematics/battery updates,
 * authentic collision measurement, deadlock detection, and priority-based
 * yielding/replanning recovery.
 */
class SimulationEngine {
public:
    /**
     * @brief Constructs a SimulationEngine owning the given warehouse and pathfinder.
     *
     * If pathfinder is null, defaults to AStarPathfinder.
     * @throws std::invalid_argument if config.timestepSeconds <= 0.
     */
    explicit SimulationEngine(
        world::Warehouse warehouse,
        std::unique_ptr<navigation::IPathfinder> pathfinder = nullptr,
        core::SimulationConfig config = {},
        core::BatteryModel batteryModel = {});

    /**
     * @brief Spawns a new robot at position if valid, traversable, and unoccupied.
     * @return Assigned RobotId on success, or std::nullopt if spawn parameters or location are invalid.
     */
    [[nodiscard]] std::optional<core::RobotId> spawnRobot(
        const core::GridPosition& position,
        double movementSpeed = 1.0,
        double initialBatteryPercentage = 100.0);

    /**
     * @brief Updates the task urgency of an existing robot for priority arbitration.
     */
    bool setRobotUrgency(core::RobotId robotId, core::TaskUrgency urgency) noexcept;

    /**
     * @brief Marks whether an existing robot is available for task scheduling.
     */
    bool setRobotAvailable(core::RobotId robotId, bool available) noexcept;

    /**
     * @brief Clears an existing robot's active route/destination while keeping it available.
     */
    bool cancelRobotTask(core::RobotId robotId) noexcept;

    /**
     * @brief Increments the completed order workload counter for an existing robot.
     */
    bool incrementRobotCompletedOrders(core::RobotId robotId) noexcept;

    /**
     * @brief Updates movement speed (cells/s) for a single robot.
     */
    bool setRobotSpeed(core::RobotId robotId, double cellsPerSecond);

    /**
     * @brief Updates movement speed (cells/s) for all robots in the fleet.
     */
    void setAllRobotsSpeed(double cellsPerSecond);

    /**
     * @brief Removes an idle robot from the simulation and vacates its cell.
     */
    bool removeIdleRobot(core::RobotId robotId);

    /**
     * @brief Returns all registered robot IDs in deterministic spawn order.
     */
    [[nodiscard]] std::vector<core::RobotId> robotIds() const;

    /**
     * @brief Plans a collision-free route and dispatches an existing robot to destination.
     */
    [[nodiscard]] DispatchResult assignDestination(
        core::RobotId robotId,
        const core::GridPosition& destination,
        std::optional<navigation::MovementCostConfig> costConfig = std::nullopt);

    /**
     * @brief Plans a collision-free route with an explicit task urgency.
     */
    [[nodiscard]] DispatchResult assignDestination(
        core::RobotId robotId,
        const core::GridPosition& destination,
        core::TaskUrgency urgency,
        std::optional<navigation::MovementCostConfig> costConfig = std::nullopt);

    /**
     * @brief Coordinates and dispatches a batch of independent robot tasks in priority order.
     */
    std::vector<DispatchResult> dispatchTasks(
        const std::vector<TaskAssignment>& assignments);

    /**
     * @brief Places a dynamic TemporaryObstacle at pos in the underlying warehouse.
     */
    bool placeTemporaryObstacle(const core::GridPosition& pos);

    /**
     * @brief Removes a dynamic TemporaryObstacle from pos in the underlying warehouse.
     */
    bool removeTemporaryObstacle(const core::GridPosition& pos);

    /**
     * @brief Clears all dynamic temporary obstacles from the warehouse.
     */
    std::size_t clearTemporaryObstacles();

    /**
     * @brief Appends a structured event to the engine's chronological event log.
     */
    void recordEvent(
        core::SimulationEventType type,
        std::string message,
        std::optional<core::RobotId> robotId = std::nullopt,
        std::optional<std::uint32_t> orderId = std::nullopt,
        std::optional<core::GridPosition> position = std::nullopt);

    /**
     * @brief Registers an observer notified at the end of every simulation timestep.
     */
    void addObserver(std::shared_ptr<ISimulationObserver> observer);

    /**
     * @brief Advances the simulation by a single fixed deterministic timestep.
     */
    StepSummary step();

    /**
     * @brief Advances the simulation for steps timesteps and returns all step summaries.
     */
    std::vector<StepSummary> run(std::size_t steps);

    /**
     * @brief Advances the simulation until all robots settle (Idle/OutOfBattery with no pending yield resume)
     *        or maxSteps is reached.
     */
    std::vector<StepSummary> runUntilAllSettled(std::size_t maxSteps);

    [[nodiscard]] const agents::Robot* findRobot(core::RobotId id) const noexcept;
    [[nodiscard]] const world::Warehouse& warehouse() const noexcept { return warehouse_; }
    [[nodiscard]] const navigation::ReservationTable& reservationTable() const noexcept {
        return reservationTable_;
    }
    [[nodiscard]] const core::SimulationConfig& config() const noexcept { return config_; }
    [[nodiscard]] const core::BatteryModel& batteryModel() const noexcept { return batteryModel_; }
    [[nodiscard]] const core::SimulationMetrics& metrics() const noexcept { return metrics_; }
    [[nodiscard]] const core::SimulationEventLog& eventLog() const noexcept { return eventLog_; }
    [[nodiscard]] const std::unordered_map<core::GridPosition, double>& cellTraffic() const noexcept {
        return cellTraffic_;
    }
    [[nodiscard]] std::vector<std::pair<core::GridPosition, double>> congestedCells() const;
    [[nodiscard]] std::uint64_t currentTimestep() const noexcept { return timestep_; }
    [[nodiscard]] double currentTimeSeconds() const noexcept { return simulationTimeSeconds_; }
    [[nodiscard]] std::size_t robotCount() const noexcept { return robots_.size(); }

private:
    agents::Robot* findRobotMutable(core::RobotId id) noexcept;
    [[nodiscard]] std::size_t defaultSpaceTimeHorizon() const noexcept;
    bool tryReplan(
        agents::Robot& robot,
        std::optional<navigation::MovementCostConfig> costConfig = std::nullopt);
    bool planCoordinatedRoute(
        agents::Robot& robot,
        const core::GridPosition& destination,
        const navigation::MovementCostConfig& costConfig,
        double* routeCostOut = nullptr);
    [[nodiscard]] std::optional<core::GridPosition> findYieldCell(
        const agents::Robot& yielder,
        const std::vector<core::GridPosition>& avoidCells) const;
    void detectAndRecoverDeadlocks();
    void updateCongestionMetrics();
    [[nodiscard]] bool hasUpcomingObstacle(const agents::Robot& robot) const noexcept;
    void measureStepCollisions(const std::vector<core::GridPosition>& prevPositions);
    [[nodiscard]] StepSummary buildStepSummary() const;

    world::Warehouse warehouse_;
    std::unique_ptr<navigation::IPathfinder> pathfinder_;
    navigation::SpaceTimeAStar spaceTimePathfinder_{};
    navigation::ReservationTable reservationTable_{};
    core::SimulationConfig config_{};
    core::BatteryModel batteryModel_{};
    core::SimulationMetrics metrics_{};
    core::SimulationEventLog eventLog_{500};
    std::unordered_map<core::GridPosition, double> cellTraffic_{};
    std::unordered_map<core::GridPosition, bool> activeCongestedFlags_{};

    std::uint32_t nextRobotId_{1};
    std::uint64_t timestep_{0};
    double simulationTimeSeconds_{0.0};

    std::vector<std::unique_ptr<agents::Robot>> robots_{};
    std::unordered_map<core::RobotId, std::size_t> robotIndexById_{};
    std::unordered_map<core::RobotId, core::GridPosition> yieldResumeDestination_{};
    std::vector<std::weak_ptr<ISimulationObserver>> observers_{};
};

} // namespace warehousemind::engine
