#pragma once

#include "warehousemind/agents/Robot.hpp"
#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/ISimulationObserver.hpp"
#include "warehousemind/navigation/IPathfinder.hpp"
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
 * @brief Core discrete-timestep simulation coordinator.
 *
 * Coordinates the Warehouse map/occupancy, IPathfinder route planning,
 * Robot kinematics/battery updates, dynamic obstacle replanning, and
 * observer notifications.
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
     * @brief Plans a route and dispatches an existing robot to destination.
     */
    [[nodiscard]] DispatchResult assignDestination(
        core::RobotId robotId,
        const core::GridPosition& destination,
        std::optional<navigation::MovementCostConfig> costConfig = std::nullopt);

    /**
     * @brief Places a dynamic TemporaryObstacle at pos in the underlying warehouse.
     */
    bool placeTemporaryObstacle(const core::GridPosition& pos) noexcept;

    /**
     * @brief Removes a dynamic TemporaryObstacle from pos in the underlying warehouse.
     */
    bool removeTemporaryObstacle(const core::GridPosition& pos) noexcept;

    /**
     * @brief Registers an observer notified at the end of every simulation timestep.
     */
    void addObserver(std::shared_ptr<ISimulationObserver> observer);

    /**
     * @brief Advances the simulation by a single fixed timestep.
     */
    StepSummary step();

    /**
     * @brief Advances the simulation for steps timesteps and returns all step summaries.
     */
    std::vector<StepSummary> run(std::size_t steps);

    /**
     * @brief Advances the simulation until all robots are Idle/OutOfBattery or maxSteps is reached.
     */
    std::vector<StepSummary> runUntilAllSettled(std::size_t maxSteps);

    [[nodiscard]] const agents::Robot* findRobot(core::RobotId id) const noexcept;
    [[nodiscard]] const world::Warehouse& warehouse() const noexcept { return warehouse_; }
    [[nodiscard]] const core::SimulationConfig& config() const noexcept { return config_; }
    [[nodiscard]] const core::BatteryModel& batteryModel() const noexcept { return batteryModel_; }
    [[nodiscard]] std::uint64_t currentTimestep() const noexcept { return timestep_; }
    [[nodiscard]] double currentTimeSeconds() const noexcept { return simulationTimeSeconds_; }
    [[nodiscard]] std::size_t robotCount() const noexcept { return robots_.size(); }

private:
    agents::Robot* findRobotMutable(core::RobotId id) noexcept;
    bool tryReplan(agents::Robot& robot);
    void advanceRobot(agents::Robot& robot);
    [[nodiscard]] StepSummary buildStepSummary() const;

    world::Warehouse warehouse_;
    std::unique_ptr<navigation::IPathfinder> pathfinder_;
    core::SimulationConfig config_{};
    core::BatteryModel batteryModel_{};

    std::uint32_t nextRobotId_{1};
    std::uint64_t timestep_{0};
    double simulationTimeSeconds_{0.0};

    std::vector<std::unique_ptr<agents::Robot>> robots_{};
    std::unordered_map<core::RobotId, std::size_t> robotIndexById_{};
    std::vector<std::weak_ptr<ISimulationObserver>> observers_{};
};

} // namespace warehousemind::engine
