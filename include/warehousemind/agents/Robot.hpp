#pragma once

#include "warehousemind/core/Types.hpp"
#include "warehousemind/navigation/IPathfinder.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace warehousemind::world {
class Warehouse;
} // namespace warehousemind::world

namespace warehousemind::agents {

/**
 * @brief Represents an autonomous warehouse robot agent.
 *
 * Encapsulates identity, spatial state, planned route, battery charge,
 * movement speed (in grid cells per second), and operational status.
 */
class Robot {
public:
    /**
     * @brief Constructs a Robot with validated parameters.
     * @throws std::invalid_argument if id is invalid, movementSpeed <= 0, or battery outside [0, 100].
     */
    Robot(
        core::RobotId id,
        core::GridPosition initialPosition,
        double movementSpeed = 1.0,
        double initialBatteryPercentage = 100.0);

    [[nodiscard]] core::RobotId id() const noexcept { return id_; }
    [[nodiscard]] core::GridPosition position() const noexcept { return position_; }
    [[nodiscard]] std::optional<core::GridPosition> destination() const noexcept { return destination_; }

    /**
     * @brief Returns the remaining planned waypoints from the next step through destination.
     */
    [[nodiscard]] std::span<const core::GridPosition> currentRoute() const noexcept;

    /**
     * @brief Returns the number of remaining grid steps in the active route.
     */
    [[nodiscard]] std::size_t remainingWaypoints() const noexcept;

    [[nodiscard]] double batteryPercentage() const noexcept { return batteryPercentage_; }
    [[nodiscard]] double movementSpeed() const noexcept { return movementSpeed_; }
    [[nodiscard]] core::RobotStatus status() const noexcept { return status_; }
    [[nodiscard]] core::TaskUrgency taskUrgency() const noexcept { return taskUrgency_; }
    [[nodiscard]] std::uint64_t waitingSteps() const noexcept { return waitingSteps_; }
    [[nodiscard]] std::uint64_t totalWaitingSteps() const noexcept { return totalWaitingSteps_; }
    [[nodiscard]] std::size_t totalCellsTraveled() const noexcept { return totalCellsTraveled_; }
    [[nodiscard]] std::size_t completedOrdersCount() const noexcept { return completedOrdersCount_; }
    [[nodiscard]] bool isAvailable() const noexcept { return available_; }

    /**
     * @brief Computes a deterministic priority score combining task urgency,
     *        waiting duration, and remaining distance to destination.
     *
     * Higher scores represent higher right-of-way priority.
     */
    [[nodiscard]] std::int64_t priorityScore() const noexcept;

    [[nodiscard]] bool hasActiveTask() const noexcept { return destination_.has_value(); }
    [[nodiscard]] bool hasNextWaypoint() const noexcept { return routeIndex_ < route_.size(); }
    [[nodiscard]] bool hasReachedDestination() const noexcept;
    [[nodiscard]] bool isLowBattery(double threshold = 15.0) const noexcept;
    [[nodiscard]] bool canMoveStep() const noexcept;

    /**
     * @brief Returns the immediate next waypoint along the active route, if any.
     */
    [[nodiscard]] std::optional<core::GridPosition> peekNextWaypoint() const noexcept;

    /**
     * @brief Plans a route to destination using pathfinder and warehouse, and assigns it if found.
     */
    [[nodiscard]] navigation::PathResult planPath(
        const world::Warehouse& warehouse,
        const navigation::IPathfinder& pathfinder,
        const core::GridPosition& destination,
        navigation::PathQueryOptions options = {});

    /**
     * @brief Moves the robot one cell forward along its calculated route inside warehouse.
     * @return true if the robot moved one cell; false if idle, blocked, out of battery, or no route.
     */
    bool stepAlongRoute(world::Warehouse& warehouse, double drainPerCell = 0.25) noexcept;

    /**
     * @brief Assigns a destination and computed route to the robot.
     *
     * If waypoints is empty and the robot is already at destination, the robot
     * transitions immediately to Idle. Otherwise, status becomes Moving (unless OutOfBattery).
     */
    void assignRoute(
        const core::GridPosition& destination,
        std::vector<core::GridPosition> waypoints);

    /**
     * @brief Replaces the active route during dynamic replanning without losing
     *        accumulated sub-cell movement progress.
     */
    void replaceRoute(std::vector<core::GridPosition> waypoints);

    /**
     * @brief Clears the current destination and route, transitioning to Idle if battery > 0.
     */
    void clearTask() noexcept;

    /**
     * @brief Marks the robot as Blocked (e.g., when its route is obstructed).
     */
    void markBlocked() noexcept;

    /**
     * @brief Records a target destination in Blocked state when initial coordination
     *        must wait for space-time congestion to clear.
     */
    void markBlockedWithDestination(const core::GridPosition& destination);

    /**
     * @brief Marks the robot as Waiting for a reserved cell and increments wait counters.
     */
    void markWaiting() noexcept;

    /**
     * @brief Advances one wait waypoint along a space-time planned route without changing position.
     */
    void commitWaitStep() noexcept;

    /**
     * @brief Resets the consecutive waiting step counter (e.g., when advancing).
     */
    void resetWaitingSteps() noexcept;

    /**
     * @brief Sets the urgency of the robot's current/next task.
     */
    void setTaskUrgency(core::TaskUrgency urgency) noexcept { taskUrgency_ = urgency; }

    /**
     * @brief Marks whether the robot is available to accept scheduled orders.
     */
    void setAvailable(bool available) noexcept { available_ = available; }

    /**
     * @brief Increments the robot's completed order workload counter.
     */
    void incrementCompletedOrders() noexcept { ++completedOrdersCount_; }

    /**
     * @brief Marks the robot as Charging when parked on a charging station.
     */
    void startCharging() noexcept;

    /**
     * @brief Updates movement speed in cells/second (must be > 0).
     * @throws std::invalid_argument if cellsPerSecond <= 0.
     */
    void setMovementSpeed(double cellsPerSecond);

    /**
     * @brief Accumulates fractional cell travel progress for a timestep of dtSeconds.
     */
    void accumulateMovement(double dtSeconds) noexcept;

    /**
     * @brief Resets accumulated sub-cell movement progress (e.g., upon stopping or blocking).
     */
    void resetMoveProgress() noexcept;

    /**
     * @brief Commits a single validated grid step to nextPos and deducts cell battery drain.
     */
    void commitStep(const core::GridPosition& nextPos, double drainPerCell) noexcept;

    /**
     * @brief Applies baseline idle battery drain for a timestep of dtSeconds.
     */
    void applyIdleBatteryDrain(double dtSeconds, double idleDrainPerSecond) noexcept;

    /**
     * @brief Recharges battery for a timestep of dtSeconds, clamping at 100.0%.
     */
    void applyCharging(double dtSeconds, double chargeRatePerSecond) noexcept;

private:
    void drainBattery(double amount) noexcept;

    core::RobotId id_{};
    core::GridPosition position_{};
    std::optional<core::GridPosition> destination_{};
    std::vector<core::GridPosition> route_{};
    std::size_t routeIndex_{0};
    double batteryPercentage_{100.0};
    double movementSpeed_{1.0};
    double moveProgress_{0.0};
    std::size_t totalCellsTraveled_{0};
    std::size_t completedOrdersCount_{0};
    std::uint64_t waitingSteps_{0};
    std::uint64_t totalWaitingSteps_{0};
    bool available_{true};
    core::TaskUrgency taskUrgency_{core::TaskUrgency::Normal};
    core::RobotStatus status_{core::RobotStatus::Idle};
};

} // namespace warehousemind::agents
