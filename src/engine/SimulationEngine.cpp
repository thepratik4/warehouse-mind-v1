#include "warehousemind/engine/SimulationEngine.hpp"

#include "warehousemind/navigation/AStarPathfinder.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace warehousemind::engine {

SimulationEngine::SimulationEngine(
    world::Warehouse warehouse,
    std::unique_ptr<navigation::IPathfinder> pathfinder,
    core::SimulationConfig config,
    core::BatteryModel batteryModel)
    : warehouse_(std::move(warehouse)),
      pathfinder_(pathfinder ? std::move(pathfinder)
                             : std::make_unique<navigation::AStarPathfinder>()),
      config_(config),
      batteryModel_(batteryModel) {
    if (!std::isfinite(config_.timestepSeconds) || config_.timestepSeconds <= 0.0) {
        throw std::invalid_argument("SimulationConfig::timestepSeconds must be finite and > 0.");
    }
}

std::optional<core::RobotId> SimulationEngine::spawnRobot(
    const core::GridPosition& position,
    double movementSpeed,
    double initialBatteryPercentage) {
    if (!std::isfinite(movementSpeed) || movementSpeed <= 0.0) {
        return std::nullopt;
    }
    if (!std::isfinite(initialBatteryPercentage) ||
        initialBatteryPercentage < 0.0 ||
        initialBatteryPercentage > 100.0) {
        return std::nullopt;
    }

    const core::RobotId id{nextRobotId_};
    if (!warehouse_.occupy(position, id)) {
        return std::nullopt;
    }

    auto robot = std::make_unique<agents::Robot>(
        id,
        position,
        movementSpeed,
        initialBatteryPercentage);

    const std::size_t index = robots_.size();
    robots_.push_back(std::move(robot));
    robotIndexById_[id] = index;
    ++nextRobotId_;

    return id;
}

DispatchResult SimulationEngine::assignDestination(
    core::RobotId robotId,
    const core::GridPosition& destination,
    std::optional<navigation::MovementCostConfig> costConfig) {
    agents::Robot* robot = findRobotMutable(robotId);
    if (robot == nullptr) {
        return DispatchResult{DispatchStatus::RobotNotFound, 0, 0.0};
    }

    if (robot->status() == core::RobotStatus::OutOfBattery ||
        robot->batteryPercentage() <= 0.0) {
        return DispatchResult{DispatchStatus::RobotOutOfBattery, 0, 0.0};
    }

    if (!warehouse_.isInside(destination)) {
        return DispatchResult{DispatchStatus::InvalidDestination, 0, 0.0};
    }

    if (!warehouse_.isTraversable(destination)) {
        return DispatchResult{DispatchStatus::InaccessibleDestination, 0, 0.0};
    }

    navigation::PathQueryOptions queryOptions;
    queryOptions.respectOccupancy = true;
    queryOptions.ignoringRobot = robotId;
    queryOptions.costConfig = costConfig;

    const navigation::PathResult pathResult = robot->planPath(
        warehouse_,
        *pathfinder_,
        destination,
        queryOptions);

    switch (pathResult.status) {
        case navigation::PathStatus::Found:
            return DispatchResult{
                DispatchStatus::Accepted,
                pathResult.waypoints.size(),
                pathResult.totalCost
            };
        case navigation::PathStatus::InvalidGoal:
            return DispatchResult{DispatchStatus::InvalidDestination, 0, 0.0};
        case navigation::PathStatus::InaccessibleGoal:
            return DispatchResult{DispatchStatus::InaccessibleDestination, 0, 0.0};
        case navigation::PathStatus::InvalidStart:
        case navigation::PathStatus::NoPathFound:
            return DispatchResult{DispatchStatus::NoPathFound, 0, 0.0};
    }

    return DispatchResult{DispatchStatus::NoPathFound, 0, 0.0};
}

bool SimulationEngine::placeTemporaryObstacle(const core::GridPosition& pos) noexcept {
    return warehouse_.placeTemporaryObstacle(pos);
}

bool SimulationEngine::removeTemporaryObstacle(const core::GridPosition& pos) noexcept {
    return warehouse_.removeTemporaryObstacle(pos);
}

void SimulationEngine::addObserver(std::shared_ptr<ISimulationObserver> observer) {
    if (observer) {
        observers_.push_back(observer);
    }
}

StepSummary SimulationEngine::step() {
    ++timestep_;
    simulationTimeSeconds_ += config_.timestepSeconds;

    for (auto& robotPtr : robots_) {
        if (robotPtr) {
            advanceRobot(*robotPtr);
        }
    }

    StepSummary summary = buildStepSummary();

    // Prune expired weak_ptr observers while notifying active observers.
    observers_.erase(
        std::remove_if(
            observers_.begin(),
            observers_.end(),
            [&summary](const std::weak_ptr<ISimulationObserver>& weakObs) {
                auto locked = weakObs.lock();
                if (!locked) {
                    return true;
                }
                locked->onStepCompleted(summary);
                return false;
            }),
        observers_.end());

    return summary;
}

std::vector<StepSummary> SimulationEngine::run(std::size_t steps) {
    std::vector<StepSummary> summaries;
    summaries.reserve(steps);
    for (std::size_t i = 0; i < steps; ++i) {
        summaries.push_back(step());
    }
    return summaries;
}

std::vector<StepSummary> SimulationEngine::runUntilAllSettled(std::size_t maxSteps) {
    std::vector<StepSummary> summaries;
    for (std::size_t i = 0; i < maxSteps; ++i) {
        auto isSettled = [this](const std::unique_ptr<agents::Robot>& robot) {
            const auto status = robot->status();
            if (status == core::RobotStatus::OutOfBattery) {
                return true;
            }
            if (status == core::RobotStatus::Idle) {
                const bool onCharger =
                    config_.allowChargingAtStation &&
                    warehouse_.getCell(robot->position()) == core::CellType::ChargingStation &&
                    robot->batteryPercentage() < 100.0;
                return !onCharger;
            }
            return false;
        };

        const bool allSettled = std::all_of(robots_.begin(), robots_.end(), isSettled);
        if (allSettled) {
            break;
        }
        summaries.push_back(step());
    }
    return summaries;
}

const agents::Robot* SimulationEngine::findRobot(core::RobotId id) const noexcept {
    const auto it = robotIndexById_.find(id);
    if (it == robotIndexById_.end()) {
        return nullptr;
    }
    return robots_[it->second].get();
}

agents::Robot* SimulationEngine::findRobotMutable(core::RobotId id) noexcept {
    const auto it = robotIndexById_.find(id);
    if (it == robotIndexById_.end()) {
        return nullptr;
    }
    return robots_[it->second].get();
}

bool SimulationEngine::tryReplan(agents::Robot& robot) {
    if (!robot.destination().has_value()) {
        return false;
    }

    const navigation::PathResult replanned = pathfinder_->findPath(
        warehouse_,
        robot.position(),
        *robot.destination(),
        navigation::PathQueryOptions{true, robot.id()});

    if (!replanned.succeeded()) {
        return false;
    }

    robot.replaceRoute(replanned.waypoints);
    return true;
}

void SimulationEngine::advanceRobot(agents::Robot& robot) {
    if (robot.status() == core::RobotStatus::OutOfBattery ||
        robot.batteryPercentage() <= 0.0) {
        return;
    }

    if (robot.status() == core::RobotStatus::Blocked) {
        if (!config_.enableAutoReplan || !tryReplan(robot)) {
            robot.applyIdleBatteryDrain(config_.timestepSeconds, batteryModel_.idleDrainPerSecond);
            return;
        }
    }

    if (robot.status() == core::RobotStatus::Moving) {
        robot.accumulateMovement(config_.timestepSeconds);

        while (robot.canMoveStep()) {
            const auto nextOpt = robot.peekNextWaypoint();
            if (!nextOpt.has_value()) {
                break;
            }

            const core::GridPosition nextPos = *nextOpt;
            if (!warehouse_.isWalkable(nextPos, robot.id())) {
                if (config_.enableAutoReplan && tryReplan(robot)) {
                    const auto replannedNext = robot.peekNextWaypoint();
                    if (!replannedNext.has_value()) {
                        break;
                    }
                    if (!warehouse_.moveOccupant(robot.position(), *replannedNext, robot.id())) {
                        robot.markBlocked();
                        break;
                    }
                    robot.commitStep(*replannedNext, batteryModel_.drainPerCell);
                } else {
                    robot.markBlocked();
                    break;
                }
            } else {
                if (!warehouse_.moveOccupant(robot.position(), nextPos, robot.id())) {
                    robot.markBlocked();
                    break;
                }
                robot.commitStep(nextPos, batteryModel_.drainPerCell);
            }

            if (robot.status() != core::RobotStatus::Moving) {
                break;
            }
        }
        return;
    }

    // Idle or Charging state handling
    const bool atChargingStation =
        warehouse_.getCell(robot.position()) == core::CellType::ChargingStation;

    if (config_.allowChargingAtStation &&
        atChargingStation &&
        robot.batteryPercentage() < 100.0) {
        robot.startCharging();
        robot.applyCharging(config_.timestepSeconds, batteryModel_.chargeRatePerSecond);
        return;
    }

    if (robot.status() == core::RobotStatus::Idle) {
        robot.applyIdleBatteryDrain(config_.timestepSeconds, batteryModel_.idleDrainPerSecond);
    }
}

StepSummary SimulationEngine::buildStepSummary() const {
    StepSummary summary;
    summary.timestep = timestep_;
    summary.simulationTimeSeconds = simulationTimeSeconds_;
    summary.robots.reserve(robots_.size());

    for (const auto& robotPtr : robots_) {
        if (!robotPtr) {
            continue;
        }
        summary.robots.push_back(RobotSnapshot{
            robotPtr->id(),
            robotPtr->position(),
            robotPtr->destination(),
            robotPtr->batteryPercentage(),
            robotPtr->movementSpeed(),
            robotPtr->status(),
            robotPtr->remainingWaypoints()
        });
    }

    return summary;
}

} // namespace warehousemind::engine
