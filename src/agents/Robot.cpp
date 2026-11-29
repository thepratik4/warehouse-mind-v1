#include "warehousemind/agents/Robot.hpp"

#include "warehousemind/world/Warehouse.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace warehousemind::agents {

Robot::Robot(
    core::RobotId id,
    core::GridPosition initialPosition,
    double movementSpeed,
    double initialBatteryPercentage)
    : id_(id),
      position_(initialPosition),
      batteryPercentage_(initialBatteryPercentage),
      movementSpeed_(movementSpeed) {
    if (!id_.isValid()) {
        throw std::invalid_argument("Robot requires a valid non-zero RobotId.");
    }
    if (!std::isfinite(movementSpeed_) || movementSpeed_ <= 0.0) {
        throw std::invalid_argument("Robot movementSpeed must be finite and strictly positive.");
    }
    if (!std::isfinite(batteryPercentage_) ||
        batteryPercentage_ < 0.0 ||
        batteryPercentage_ > 100.0) {
        throw std::invalid_argument("Robot initialBatteryPercentage must be within [0.0, 100.0].");
    }

    if (batteryPercentage_ <= 0.0) {
        batteryPercentage_ = 0.0;
        status_ = core::RobotStatus::OutOfBattery;
    }
}

std::span<const core::GridPosition> Robot::currentRoute() const noexcept {
    if (routeIndex_ >= route_.size()) {
        return {};
    }
    return std::span<const core::GridPosition>(route_).subspan(routeIndex_);
}

std::size_t Robot::remainingWaypoints() const noexcept {
    return (routeIndex_ < route_.size()) ? (route_.size() - routeIndex_) : 0;
}

bool Robot::hasReachedDestination() const noexcept {
    return destination_.has_value() && position_ == *destination_;
}

bool Robot::isLowBattery(double threshold) const noexcept {
    return batteryPercentage_ <= threshold;
}

bool Robot::canMoveStep() const noexcept {
    return status_ == core::RobotStatus::Moving &&
           batteryPercentage_ > 0.0 &&
           hasNextWaypoint() &&
           moveProgress_ >= 1.0 - 1e-9;
}

std::optional<core::GridPosition> Robot::peekNextWaypoint() const noexcept {
    if (!hasNextWaypoint()) {
        return std::nullopt;
    }
    return route_[routeIndex_];
}

navigation::PathResult Robot::planPath(
    const world::Warehouse& warehouse,
    const navigation::IPathfinder& pathfinder,
    const core::GridPosition& destination,
    navigation::PathQueryOptions options) {
    if (status_ == core::RobotStatus::OutOfBattery || batteryPercentage_ <= 0.0) {
        status_ = core::RobotStatus::OutOfBattery;
        return navigation::PathResult{navigation::PathStatus::NoPathFound, {}, 0.0};
    }

    if (!options.ignoringRobot.has_value()) {
        options.ignoringRobot = id_;
    }

    navigation::PathResult result = pathfinder.findPath(
        warehouse,
        position_,
        destination,
        options);

    if (result.succeeded()) {
        assignRoute(destination, result.waypoints);
    }

    return result;
}

bool Robot::stepAlongRoute(world::Warehouse& warehouse, double drainPerCell) noexcept {
    if (status_ != core::RobotStatus::Moving ||
        batteryPercentage_ <= 0.0 ||
        !hasNextWaypoint()) {
        return false;
    }

    const core::GridPosition nextPos = route_[routeIndex_];
    if (!warehouse.moveOccupant(position_, nextPos, id_)) {
        markBlocked();
        return false;
    }

    commitStep(nextPos, drainPerCell);
    return true;
}

void Robot::assignRoute(
    const core::GridPosition& destination,
    std::vector<core::GridPosition> waypoints) {
    if (status_ == core::RobotStatus::OutOfBattery || batteryPercentage_ <= 0.0) {
        status_ = core::RobotStatus::OutOfBattery;
        return;
    }

    destination_ = destination;
    route_ = std::move(waypoints);
    routeIndex_ = 0;
    moveProgress_ = 0.0;

    if (!hasNextWaypoint() && position_ == destination) {
        status_ = core::RobotStatus::Idle;
    } else {
        status_ = core::RobotStatus::Moving;
    }
}

void Robot::replaceRoute(std::vector<core::GridPosition> waypoints) {
    if (status_ == core::RobotStatus::OutOfBattery || batteryPercentage_ <= 0.0) {
        status_ = core::RobotStatus::OutOfBattery;
        return;
    }

    route_ = std::move(waypoints);
    routeIndex_ = 0;

    if (!hasNextWaypoint() && hasReachedDestination()) {
        moveProgress_ = 0.0;
        status_ = core::RobotStatus::Idle;
    } else if (hasNextWaypoint()) {
        status_ = core::RobotStatus::Moving;
    }
}

void Robot::clearTask() noexcept {
    destination_.reset();
    route_.clear();
    routeIndex_ = 0;
    moveProgress_ = 0.0;
    if (status_ != core::RobotStatus::OutOfBattery) {
        status_ = core::RobotStatus::Idle;
    }
}

void Robot::markBlocked() noexcept {
    if (status_ != core::RobotStatus::OutOfBattery) {
        moveProgress_ = 0.0;
        status_ = core::RobotStatus::Blocked;
    }
}

void Robot::startCharging() noexcept {
    if (batteryPercentage_ < 100.0) {
        moveProgress_ = 0.0;
        status_ = core::RobotStatus::Charging;
    }
}

void Robot::setMovementSpeed(double cellsPerSecond) {
    if (!std::isfinite(cellsPerSecond) || cellsPerSecond <= 0.0) {
        throw std::invalid_argument("Robot movementSpeed must be finite and strictly positive.");
    }
    movementSpeed_ = cellsPerSecond;
}

void Robot::accumulateMovement(double dtSeconds) noexcept {
    if (status_ != core::RobotStatus::Moving || dtSeconds <= 0.0 || batteryPercentage_ <= 0.0) {
        return;
    }
    moveProgress_ += movementSpeed_ * dtSeconds;
}

void Robot::resetMoveProgress() noexcept {
    moveProgress_ = 0.0;
}

void Robot::commitStep(const core::GridPosition& nextPos, double drainPerCell) noexcept {
    position_ = nextPos;
    ++totalCellsTraveled_;
    if (routeIndex_ < route_.size()) {
        ++routeIndex_;
    }

    moveProgress_ = std::max(0.0, moveProgress_ - 1.0);
    drainBattery(drainPerCell);

    if (batteryPercentage_ <= 0.0) {
        status_ = core::RobotStatus::OutOfBattery;
        moveProgress_ = 0.0;
        return;
    }

    if (!hasNextWaypoint()) {
        moveProgress_ = 0.0;
        status_ = core::RobotStatus::Idle;
    }
}

void Robot::applyIdleBatteryDrain(double dtSeconds, double idleDrainPerSecond) noexcept {
    if (dtSeconds <= 0.0 || idleDrainPerSecond <= 0.0 || status_ == core::RobotStatus::OutOfBattery) {
        return;
    }
    drainBattery(dtSeconds * idleDrainPerSecond);
    if (batteryPercentage_ <= 0.0) {
        status_ = core::RobotStatus::OutOfBattery;
    }
}

void Robot::applyCharging(double dtSeconds, double chargeRatePerSecond) noexcept {
    if (dtSeconds <= 0.0 || chargeRatePerSecond <= 0.0) {
        return;
    }
    batteryPercentage_ = std::min(100.0, batteryPercentage_ + dtSeconds * chargeRatePerSecond);
    if (batteryPercentage_ >= 100.0) {
        status_ = core::RobotStatus::Idle;
    } else if (batteryPercentage_ > 0.0) {
        status_ = core::RobotStatus::Charging;
    }
}

void Robot::drainBattery(double amount) noexcept {
    if (amount <= 0.0) {
        return;
    }
    batteryPercentage_ = std::max(0.0, batteryPercentage_ - amount);
}

} // namespace warehousemind::agents
