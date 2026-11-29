#include "warehousemind/engine/SimulationEngine.hpp"

#include "warehousemind/navigation/AStarPathfinder.hpp"

#include <algorithm>
#include <cmath>
#include <queue>
#include <stdexcept>
#include <unordered_set>

namespace warehousemind::engine {

namespace {

[[nodiscard]] bool hasHigherPriority(
    const agents::Robot& a,
    const agents::Robot& b) noexcept {
    const std::int64_t scoreA = a.priorityScore();
    const std::int64_t scoreB = b.priorityScore();
    if (scoreA != scoreB) {
        return scoreA > scoreB;
    }
    return a.id().value < b.id().value;
}

} // namespace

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

    if (config_.enableSpaceTimeCoordination) {
        reservationTable_.setStationaryHold(id, position, timestep_);
    }

    const std::size_t index = robots_.size();
    robots_.push_back(std::move(robot));
    robotIndexById_[id] = index;
    ++nextRobotId_;

    recordEvent(
        core::SimulationEventType::RobotSpawned,
        "Spawned robot #" + std::to_string(id.value),
        id,
        std::nullopt,
        position);

    return id;
}

bool SimulationEngine::setRobotUrgency(core::RobotId robotId, core::TaskUrgency urgency) noexcept {
    agents::Robot* robot = findRobotMutable(robotId);
    if (robot == nullptr) {
        return false;
    }
    robot->setTaskUrgency(urgency);
    return true;
}

bool SimulationEngine::setRobotAvailable(core::RobotId robotId, bool available) noexcept {
    agents::Robot* robot = findRobotMutable(robotId);
    if (robot == nullptr) {
        return false;
    }
    robot->setAvailable(available);
    if (!available) {
        cancelRobotTask(robotId);
    }
    return true;
}

bool SimulationEngine::cancelRobotTask(core::RobotId robotId) noexcept {
    agents::Robot* robot = findRobotMutable(robotId);
    if (robot == nullptr) {
        return false;
    }
    robot->clearTask();
    yieldResumeDestination_.erase(robotId);
    if (config_.enableSpaceTimeCoordination) {
        reservationTable_.clearRobotReservationsFrom(robotId, timestep_);
        reservationTable_.setStationaryHold(robotId, robot->position(), timestep_);
    }
    return true;
}

bool SimulationEngine::incrementRobotCompletedOrders(core::RobotId robotId) noexcept {
    agents::Robot* robot = findRobotMutable(robotId);
    if (robot == nullptr) {
        return false;
    }
    robot->incrementCompletedOrders();
    return true;
}

bool SimulationEngine::setRobotSpeed(core::RobotId robotId, double cellsPerSecond) {
    agents::Robot* robot = findRobotMutable(robotId);
    if (robot == nullptr) {
        return false;
    }
    robot->setMovementSpeed(cellsPerSecond);
    return true;
}

void SimulationEngine::setAllRobotsSpeed(double cellsPerSecond) {
    if (!std::isfinite(cellsPerSecond) || cellsPerSecond <= 0.0) {
        throw std::invalid_argument("Robot movementSpeed must be finite and strictly positive.");
    }
    for (auto& robotPtr : robots_) {
        if (robotPtr) {
            robotPtr->setMovementSpeed(cellsPerSecond);
        }
    }
}

bool SimulationEngine::removeIdleRobot(core::RobotId robotId) {
    const auto it = robotIndexById_.find(robotId);
    if (it == robotIndexById_.end()) {
        return false;
    }
    const std::size_t idx = it->second;
    const auto& robot = *robots_[idx];
    if (robot.hasActiveTask()) {
        return false;
    }
    warehouse_.vacate(robot.position(), robotId);
    reservationTable_.clearRobotReservations(robotId);
    yieldResumeDestination_.erase(robotId);

    const std::size_t lastIdx = robots_.size() - 1;
    if (idx != lastIdx) {
        robots_[idx] = std::move(robots_[lastIdx]);
        robotIndexById_[robots_[idx]->id()] = idx;
    }
    robots_.pop_back();
    robotIndexById_.erase(robotId);
    return true;
}

std::vector<core::RobotId> SimulationEngine::robotIds() const {
    std::vector<core::RobotId> ids;
    ids.reserve(robots_.size());
    for (const auto& r : robots_) {
        if (r) {
            ids.push_back(r->id());
        }
    }
    return ids;
}

std::size_t SimulationEngine::defaultSpaceTimeHorizon() const noexcept {
    const std::size_t span =
        static_cast<std::size_t>(warehouse_.width() + warehouse_.height()) * 4;
    return std::max<std::size_t>(160, span);
}

bool SimulationEngine::planCoordinatedRoute(
    agents::Robot& robot,
    const core::GridPosition& destination,
    const navigation::MovementCostConfig& costConfig,
    double* routeCostOut) {
    reservationTable_.clearRobotReservationsFrom(robot.id(), timestep_);

    navigation::SpaceTimeQueryOptions stOptions;
    stOptions.startTimestep = timestep_;
    stOptions.robotId = robot.id();
    stOptions.costConfig = costConfig;
    stOptions.waitStepCost = 1.0;
    stOptions.maxTimeHorizon = defaultSpaceTimeHorizon();
    stOptions.holdAtGoal = true;
    if (config_.enableCongestionAwareRouting && !cellTraffic_.empty()) {
        stOptions.congestionPenalties = &cellTraffic_;
        stOptions.congestionWeight = config_.congestionPenaltyWeight;
    }

    const navigation::PathResult result = spaceTimePathfinder_.findPath(
        warehouse_,
        reservationTable_,
        robot.position(),
        destination,
        stOptions);

    if (!result.succeeded()) {
        // Keep the robot's current position protected while stationary
        reservationTable_.setStationaryHold(robot.id(), robot.position(), timestep_);
        return false;
    }

    if (!reservationTable_.reserveTrajectory(
            robot.id(),
            robot.position(),
            timestep_,
            result.waypoints,
            /*holdAtEnd=*/true)) {
        reservationTable_.setStationaryHold(robot.id(), robot.position(), timestep_);
        return false;
    }

    robot.assignRoute(destination, result.waypoints);
    if (routeCostOut != nullptr) {
        *routeCostOut = result.totalCost;
    }
    return true;
}

DispatchResult SimulationEngine::assignDestination(
    core::RobotId robotId,
    const core::GridPosition& destination,
    std::optional<navigation::MovementCostConfig> costConfig) {
    agents::Robot* robot = findRobotMutable(robotId);
    if (robot == nullptr) {
        return DispatchResult{DispatchStatus::RobotNotFound, 0, 0.0};
    }
    return assignDestination(robotId, destination, robot->taskUrgency(), costConfig);
}

DispatchResult SimulationEngine::assignDestination(
    core::RobotId robotId,
    const core::GridPosition& destination,
    core::TaskUrgency urgency,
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

    robot->setTaskUrgency(urgency);
    yieldResumeDestination_.erase(robotId);

    if (config_.enableSpaceTimeCoordination) {
        const navigation::MovementCostConfig resolvedCosts =
            costConfig.value_or(navigation::MovementCostConfig{});
        double routeCost = 0.0;
        if (planCoordinatedRoute(*robot, destination, resolvedCosts, &routeCost)) {
            return DispatchResult{
                DispatchStatus::Accepted,
                robot->remainingWaypoints(),
                routeCost
            };
        }

        const auto occupant = warehouse_.occupantAt(destination);
        if (occupant.has_value() && *occupant != robotId) {
            // Destination is occupied by another robot; check if static path exists
            const navigation::PathResult spatial = pathfinder_->findPath(
                warehouse_,
                robot->position(),
                destination,
                navigation::PathQueryOptions{false, robotId});
            if (!spatial.succeeded()) {
                return DispatchResult{DispatchStatus::NoPathFound, 0, 0.0};
            }
            return DispatchResult{DispatchStatus::NoPathFound, 0, 0.0};
        }

        return DispatchResult{DispatchStatus::NoPathFound, 0, 0.0};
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

std::vector<DispatchResult> SimulationEngine::dispatchTasks(
    const std::vector<TaskAssignment>& assignments) {
    std::vector<DispatchResult> results(assignments.size());

    // First validate all assignments and clear prior reservations for batch robots
    // so robots starting on each other's destinations can swap cleanly.
    std::vector<std::size_t> validIndices;
    validIndices.reserve(assignments.size());

    for (std::size_t i = 0; i < assignments.size(); ++i) {
        const auto& task = assignments[i];
        agents::Robot* robot = findRobotMutable(task.robotId);
        if (robot == nullptr) {
            results[i] = DispatchResult{DispatchStatus::RobotNotFound, 0, 0.0};
            continue;
        }
        if (robot->status() == core::RobotStatus::OutOfBattery ||
            robot->batteryPercentage() <= 0.0) {
            results[i] = DispatchResult{DispatchStatus::RobotOutOfBattery, 0, 0.0};
            continue;
        }
        if (!warehouse_.isInside(task.destination)) {
            results[i] = DispatchResult{DispatchStatus::InvalidDestination, 0, 0.0};
            continue;
        }
        if (!warehouse_.isTraversable(task.destination)) {
            results[i] = DispatchResult{DispatchStatus::InaccessibleDestination, 0, 0.0};
            continue;
        }

        robot->setTaskUrgency(task.urgency);
        yieldResumeDestination_.erase(task.robotId);
        if (config_.enableSpaceTimeCoordination) {
            reservationTable_.clearRobotReservationsFrom(task.robotId, timestep_);
            reservationTable_.reserveVertex(task.robotId, robot->position(), timestep_);
        }
        validIndices.push_back(i);
    }

    // Sort batch in deterministic descending priority order
    std::sort(
        validIndices.begin(),
        validIndices.end(),
        [this, &assignments](std::size_t a, std::size_t b) noexcept {
            const auto* ra = findRobot(assignments[a].robotId);
            const auto* rb = findRobot(assignments[b].robotId);
            if (ra == nullptr || rb == nullptr) {
                return a < b;
            }
            return hasHigherPriority(*ra, *rb);
        });

    for (const std::size_t i : validIndices) {
        const auto& task = assignments[i];
        agents::Robot* robot = findRobotMutable(task.robotId);
        if (robot == nullptr) {
            continue;
        }

        if (config_.enableSpaceTimeCoordination) {
            const navigation::MovementCostConfig resolvedCosts =
                task.costConfig.value_or(navigation::MovementCostConfig{});
            double routeCost = 0.0;
            if (planCoordinatedRoute(*robot, task.destination, resolvedCosts, &routeCost)) {
                results[i] = DispatchResult{
                    DispatchStatus::Accepted,
                    robot->remainingWaypoints(),
                    routeCost
                };
            } else {
                // Check if a spatial path exists ignoring occupancy; if so, enter Blocked
                // so dynamic replanning and deadlock recovery can schedule it as space opens.
                const navigation::PathResult spatial = pathfinder_->findPath(
                    warehouse_,
                    robot->position(),
                    task.destination,
                    navigation::PathQueryOptions{false, task.robotId});
                if (spatial.succeeded()) {
                    robot->markBlockedWithDestination(task.destination);
                    reservationTable_.setStationaryHold(robot->id(), robot->position(), timestep_);
                    results[i] = DispatchResult{DispatchStatus::Accepted, 0, 0.0};
                } else {
                    reservationTable_.setStationaryHold(robot->id(), robot->position(), timestep_);
                    results[i] = DispatchResult{DispatchStatus::NoPathFound, 0, 0.0};
                }
            }
        } else {
            results[i] = assignDestination(
                task.robotId,
                task.destination,
                task.urgency,
                task.costConfig);
        }
    }

    return results;
}

bool SimulationEngine::placeTemporaryObstacle(const core::GridPosition& pos) {
    if (!warehouse_.placeTemporaryObstacle(pos)) {
        return false;
    }
    recordEvent(
        core::SimulationEventType::ObstaclePlaced,
        "Placed temporary obstacle at (" + std::to_string(pos.x) + ", " + std::to_string(pos.y) + ")",
        std::nullopt,
        std::nullopt,
        pos);
    return true;
}

bool SimulationEngine::removeTemporaryObstacle(const core::GridPosition& pos) {
    if (!warehouse_.removeTemporaryObstacle(pos)) {
        return false;
    }
    recordEvent(
        core::SimulationEventType::ObstacleRemoved,
        "Removed temporary obstacle at (" + std::to_string(pos.x) + ", " + std::to_string(pos.y) + ")",
        std::nullopt,
        std::nullopt,
        pos);
    return true;
}

std::size_t SimulationEngine::clearTemporaryObstacles() {
    const std::size_t removed = warehouse_.clearTemporaryObstacles();
    if (removed > 0) {
        recordEvent(
            core::SimulationEventType::ObstacleRemoved,
            "Cleared " + std::to_string(removed) + " temporary obstacle(s)");
    }
    return removed;
}

void SimulationEngine::recordEvent(
    core::SimulationEventType type,
    std::string message,
    std::optional<core::RobotId> robotId,
    std::optional<std::uint32_t> orderId,
    std::optional<core::GridPosition> position) {
    eventLog_.record(timestep_, type, std::move(message), robotId, orderId, position);
}

std::vector<std::pair<core::GridPosition, double>> SimulationEngine::congestedCells() const {
    std::vector<std::pair<core::GridPosition, double>> cells;
    for (const auto& [pos, traffic] : cellTraffic_) {
        if (traffic >= config_.congestionAlertThreshold) {
            cells.emplace_back(pos, traffic);
        }
    }
    std::sort(
        cells.begin(),
        cells.end(),
        [](const auto& a, const auto& b) noexcept {
            if (a.second != b.second) {
                return a.second > b.second;
            }
            return a.first < b.first;
        });
    return cells;
}

bool SimulationEngine::hasUpcomingObstacle(const agents::Robot& robot) const noexcept {
    if (config_.obstacleLookaheadSteps == 0) {
        return false;
    }
    const auto route = robot.currentRoute();
    const std::size_t limit = std::min(config_.obstacleLookaheadSteps, route.size());
    for (std::size_t i = 0; i < limit; ++i) {
        if (!warehouse_.isTraversable(route[i])) {
            return true;
        }
    }
    return false;
}

void SimulationEngine::updateCongestionMetrics() {
    // Exponential decay of historical traffic density
    for (auto it = cellTraffic_.begin(); it != cellTraffic_.end();) {
        it->second *= 0.85;
        if (it->second < 0.05) {
            activeCongestedFlags_.erase(it->first);
            it = cellTraffic_.erase(it);
        } else {
            ++it;
        }
    }

    for (const auto& robotPtr : robots_) {
        if (!robotPtr) {
            continue;
        }
        const core::GridPosition pos = robotPtr->position();
        const double weight =
            (robotPtr->status() == core::RobotStatus::Waiting ||
             robotPtr->status() == core::RobotStatus::Blocked)
                ? 1.75
                : 0.75;
        cellTraffic_[pos] += weight;
    }

    std::size_t activeHotspots = 0;
    for (const auto& [pos, traffic] : cellTraffic_) {
        const bool isCongested = traffic >= config_.congestionAlertThreshold;
        bool& wasCongested = activeCongestedFlags_[pos];
        if (isCongested) {
            ++activeHotspots;
            if (!wasCongested) {
                ++metrics_.congestionEvents;
                recordEvent(
                    core::SimulationEventType::CongestionDetected,
                    "Congestion hotspot at (" + std::to_string(pos.x) + ", " +
                        std::to_string(pos.y) + ")",
                    std::nullopt,
                    std::nullopt,
                    pos);
            }
        }
        wasCongested = isCongested;
    }
    metrics_.activeCongestedCells = activeHotspots;
}

void SimulationEngine::addObserver(std::shared_ptr<ISimulationObserver> observer) {
    if (observer) {
        observers_.push_back(observer);
    }
}

bool SimulationEngine::tryReplan(
    agents::Robot& robot,
    std::optional<navigation::MovementCostConfig> costConfig) {
    if (!robot.destination().has_value()) {
        return false;
    }

    if (config_.enableSpaceTimeCoordination) {
        const navigation::MovementCostConfig resolvedCosts =
            costConfig.value_or(navigation::MovementCostConfig{});
        if (planCoordinatedRoute(robot, *robot.destination(), resolvedCosts)) {
            ++metrics_.replanEvents;
            recordEvent(
                core::SimulationEventType::RouteRecalculated,
                "Recalculated route for robot #" + std::to_string(robot.id().value),
                robot.id(),
                std::nullopt,
                robot.position());
            return true;
        }
        return false;
    }

    navigation::PathQueryOptions nonCoordOpts{
        true,
        robot.id(),
        navigation::MovementConnectivity::FourWay,
        costConfig
    };
    if (config_.enableCongestionAwareRouting && !cellTraffic_.empty()) {
        const auto* trafficPtr = &cellTraffic_;
        const double weight = config_.congestionPenaltyWeight;
        const navigation::MovementCostConfig baseCosts =
            costConfig.value_or(navigation::MovementCostConfig{});
        nonCoordOpts.customStepCost =
            [trafficPtr, weight, baseCosts](
                const world::Warehouse& wh,
                const core::GridPosition&,
                const core::GridPosition& to) -> std::optional<double> {
            const auto cellOpt = wh.getCell(to);
            if (!cellOpt.has_value()) {
                return std::nullopt;
            }
            double cost = baseCosts.costFor(*cellOpt);
            const auto tIt = trafficPtr->find(to);
            if (tIt != trafficPtr->end() && tIt->second > 0.0) {
                cost += tIt->second * weight;
            }
            return cost;
        };
    }

    const navigation::PathResult replanned = pathfinder_->findPath(
        warehouse_,
        robot.position(),
        *robot.destination(),
        nonCoordOpts);

    if (!replanned.succeeded()) {
        return false;
    }

    robot.replaceRoute(replanned.waypoints);
    ++metrics_.replanEvents;
    return true;
}

std::optional<core::GridPosition> SimulationEngine::findYieldCell(
    const agents::Robot& yielder,
    const std::vector<core::GridPosition>& avoidCells) const {
    std::unordered_set<core::GridPosition> avoidSet(avoidCells.begin(), avoidCells.end());
    std::unordered_set<core::GridPosition> visited;
    std::queue<core::GridPosition> bfs;

    const core::GridPosition origin = yielder.position();
    visited.insert(origin);
    bfs.push(origin);

    std::optional<core::GridPosition> fallbackCandidate;
    while (!bfs.empty()) {
        const core::GridPosition curr = bfs.front();
        bfs.pop();

        if (curr != origin && !warehouse_.isOccupied(curr)) {
            if (avoidSet.find(curr) == avoidSet.end()) {
                return curr;
            }
            if (!fallbackCandidate.has_value()) {
                fallbackCandidate = curr;
            }
        }

        const auto neighbors = warehouse_.getTraversableNeighbors(curr, /*ignoreOccupancy=*/true);
        for (const auto& next : neighbors) {
            if (visited.insert(next).second) {
                const auto occupant = warehouse_.occupantAt(next);
                if (!occupant.has_value() || *occupant == yielder.id()) {
                    bfs.push(next);
                }
            }
        }
    }

    return fallbackCandidate;
}

void SimulationEngine::detectAndRecoverDeadlocks() {
    const std::size_t n = robots_.size();
    if (n < 2) {
        return;
    }

    // Build Wait-For Graph among robots that want to advance but are Waiting or Blocked
    std::unordered_map<core::RobotId, core::RobotId> waitFor;
    std::vector<std::size_t> stalledIndices;

    for (std::size_t i = 0; i < n; ++i) {
        const auto& robot = *robots_[i];
        const auto status = robot.status();
        if ((status != core::RobotStatus::Waiting && status != core::RobotStatus::Blocked) ||
            !robot.destination().has_value() ||
            robot.position() == *robot.destination()) {
            continue;
        }

        std::optional<core::GridPosition> desiredCell;
        if (const auto nextWp = robot.peekNextWaypoint();
            nextWp.has_value() && *nextWp != robot.position()) {
            const auto immediateOcc = warehouse_.occupantAt(*nextWp);
            if (immediateOcc.has_value() && *immediateOcc != robot.id()) {
                desiredCell = *nextWp;
            }
        }
        if (!desiredCell.has_value()) {
            const navigation::PathResult spatial = pathfinder_->findPath(
                warehouse_,
                robot.position(),
                *robot.destination(),
                navigation::PathQueryOptions{false, robot.id()});
            if (spatial.succeeded()) {
                for (const core::GridPosition& wp : spatial.waypoints) {
                    const auto occ = warehouse_.occupantAt(wp);
                    if (occ.has_value() && *occ != robot.id()) {
                        desiredCell = wp;
                        break;
                    }
                }
            }
        }

        if (desiredCell.has_value()) {
            const auto blockerOpt = warehouse_.occupantAt(*desiredCell);
            if (blockerOpt.has_value() && *blockerOpt != robot.id()) {
                waitFor[robot.id()] = *blockerOpt;
            }
        }

        if (robot.waitingSteps() >= config_.deadlockWaitThreshold) {
            stalledIndices.push_back(i);
        }
    }

    // 1. Cycle detection in Wait-For Graph
    std::vector<core::RobotId> deadlockGroup;
    std::unordered_map<core::RobotId, int> color; // 0=unvisited, 1=visiting, 2=done

    for (const auto& [startId, _] : waitFor) {
        if (color[startId] != 0) {
            continue;
        }

        std::vector<core::RobotId> chain;
        core::RobotId curr = startId;
        while (curr.isValid() && color[curr] == 0) {
            color[curr] = 1;
            chain.push_back(curr);
            const auto nextIt = waitFor.find(curr);
            if (nextIt == waitFor.end()) {
                curr = core::kInvalidRobotId;
                break;
            }
            curr = nextIt->second;
        }

        if (curr.isValid() && color[curr] == 1) {
            const auto cycleBegin = std::find(chain.begin(), chain.end(), curr);
            if (cycleBegin != chain.end()) {
                deadlockGroup.assign(cycleBegin, chain.end());
            }
        }

        for (const core::RobotId id : chain) {
            color[id] = 2;
        }

        if (!deadlockGroup.empty()) {
            break;
        }
    }

    // 2. Fallback: stalled robot blocked by an Idle/Blocked neighbor past threshold
    if (deadlockGroup.empty() && !stalledIndices.empty()) {
        for (const std::size_t idx : stalledIndices) {
            const core::RobotId stalledId = robots_[idx]->id();
            const auto wfIt = waitFor.find(stalledId);
            if (wfIt != waitFor.end()) {
                deadlockGroup.push_back(stalledId);
                deadlockGroup.push_back(wfIt->second);
                break;
            }
        }
    }

    if (deadlockGroup.size() < 2) {
        return;
    }

    ++metrics_.deadlocksDetected;
    recordEvent(
        core::SimulationEventType::DeadlockDetected,
        "Deadlock detected among " + std::to_string(deadlockGroup.size()) + " robots");

    // Sort involved robots deterministically by descending priority
    std::vector<agents::Robot*> involved;
    involved.reserve(deadlockGroup.size());
    for (const core::RobotId id : deadlockGroup) {
        if (auto* r = findRobotMutable(id)) {
            involved.push_back(r);
        }
    }
    if (involved.size() < 2) {
        return;
    }

    std::sort(
        involved.begin(),
        involved.end(),
        [](const agents::Robot* a, const agents::Robot* b) noexcept {
            return hasHigherPriority(*a, *b);
        });

    agents::Robot* winner = involved.front();
    agents::Robot* yielder = involved.back();

    // Compute each robot's desired corridor cells so the yielder steps off the shared path
    auto idealPathFor = [this](const agents::Robot& r) -> std::vector<core::GridPosition> {
        if (!r.destination().has_value()) {
            return {};
        }
        const navigation::PathResult res = pathfinder_->findPath(
            warehouse_,
            r.position(),
            *r.destination(),
            navigation::PathQueryOptions{false, r.id()});
        return res.succeeded() ? res.waypoints : std::vector<core::GridPosition>{};
    };

    const std::vector<core::GridPosition> winnerCorridor = idealPathFor(*winner);
    std::optional<core::GridPosition> yieldCellOpt = findYieldCell(*yielder, winnerCorridor);

    // If the lowest-priority robot is boxed in behind the winner (e.g., at a corridor dead-end),
    // choose the highest-priority robot that CAN reach a passing bay so both can clear.
    agents::Robot* activeYielder = yielder;
    if (!yieldCellOpt.has_value()) {
        const std::vector<core::GridPosition> yielderCorridor = idealPathFor(*yielder);
        for (auto it = involved.rbegin(); it != involved.rend(); ++it) {
            agents::Robot* candidate = *it;
            if (candidate == yielder) {
                continue;
            }
            const auto altYield = findYieldCell(*candidate, yielderCorridor);
            if (altYield.has_value()) {
                activeYielder = candidate;
                yieldCellOpt = altYield;
                break;
            }
        }
    }

    // Clear reservations for all involved robots and re-coordinate around yield -> others
    for (agents::Robot* r : involved) {
        reservationTable_.clearRobotReservationsFrom(r->id(), timestep_);
    }

    bool recovered = false;
    if (yieldCellOpt.has_value()) {
        if (activeYielder->destination().has_value() &&
            yieldResumeDestination_.find(activeYielder->id()) == yieldResumeDestination_.end()) {
            yieldResumeDestination_[activeYielder->id()] = *activeYielder->destination();
        } else if (!activeYielder->destination().has_value() &&
                   yieldResumeDestination_.find(activeYielder->id()) == yieldResumeDestination_.end()) {
            // Only return an idle yielder to its previous spot if no involved robot
            // actually has that exact cell as its final destination.
            const core::GridPosition idlePos = activeYielder->position();
            const bool claimedAsGoal = std::any_of(
                involved.begin(),
                involved.end(),
                [activeYielder, &idlePos](const agents::Robot* r) noexcept {
                    return r != activeYielder &&
                           r->destination().has_value() &&
                           *r->destination() == idlePos;
                });
            if (!claimedAsGoal) {
                yieldResumeDestination_[activeYielder->id()] = idlePos;
            }
        }

        if (planCoordinatedRoute(*activeYielder, *yieldCellOpt, navigation::MovementCostConfig{})) {
            ++metrics_.replanEvents;
            recovered = true;
        }
    }

    for (agents::Robot* r : involved) {
        if (r == activeYielder && recovered) {
            continue;
        }
        if (r->destination().has_value()) {
            if (planCoordinatedRoute(*r, *r->destination(), navigation::MovementCostConfig{})) {
                ++metrics_.replanEvents;
                recovered = true;
            }
        } else {
            reservationTable_.setStationaryHold(r->id(), r->position(), timestep_);
        }
    }

    if (recovered) {
        ++metrics_.deadlocksResolved;
        recordEvent(
            core::SimulationEventType::DeadlockResolved,
            "Resolved deadlock by yielding robot #" + std::to_string(activeYielder->id().value),
            activeYielder->id());
    }
}

void SimulationEngine::measureStepCollisions(const std::vector<core::GridPosition>& prevPositions) {
    const std::size_t n = robots_.size();
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = i + 1; j < n; ++j) {
            const core::GridPosition posI = robots_[i]->position();
            const core::GridPosition posJ = robots_[j]->position();

            if (posI == posJ) {
                ++metrics_.vertexCollisions;
            }

            if (prevPositions[i] == posJ &&
                prevPositions[j] == posI &&
                prevPositions[i] != posI) {
                ++metrics_.edgeSwapCollisions;
            }
        }
    }
}

StepSummary SimulationEngine::step() {
    const std::size_t n = robots_.size();
    std::vector<core::GridPosition> prevPositions(n);
    for (std::size_t i = 0; i < n; ++i) {
        prevPositions[i] = robots_[i]->position();
    }

    // Resume any yielder that reached its temporary pull-off cell
    if (config_.enableSpaceTimeCoordination && !yieldResumeDestination_.empty()) {
        std::vector<core::RobotId> readyToResume;
        for (const auto& [robotId, _] : yieldResumeDestination_) {
            const auto* robot = findRobot(robotId);
            if (robot != nullptr &&
                robot->status() == core::RobotStatus::Idle &&
                !robot->hasNextWaypoint()) {
                readyToResume.push_back(robotId);
            }
        }
        for (const core::RobotId robotId : readyToResume) {
            const core::GridPosition targetDest = yieldResumeDestination_[robotId];
            auto* robot = findRobotMutable(robotId);
            if (robot != nullptr && robot->position() == targetDest) {
                yieldResumeDestination_.erase(robotId);
            } else if (robot != nullptr) {
                if (planCoordinatedRoute(*robot, targetDest, navigation::MovementCostConfig{})) {
                    yieldResumeDestination_.erase(robotId);
                    ++metrics_.replanEvents;
                } else {
                    const navigation::PathResult spatial = pathfinder_->findPath(
                        warehouse_,
                        robot->position(),
                        targetDest,
                        navigation::PathQueryOptions{false, robotId});
                    if (spatial.succeeded()) {
                        robot->markBlockedWithDestination(targetDest);
                        yieldResumeDestination_.erase(robotId);
                    }
                }
            }
        }
    }

    // Deterministic priority order (highest priority first)
    std::vector<std::size_t> order(n);
    for (std::size_t i = 0; i < n; ++i) {
        order[i] = i;
    }
    std::sort(
        order.begin(),
        order.end(),
        [this](std::size_t a, std::size_t b) noexcept {
            return hasHigherPriority(*robots_[a], *robots_[b]);
        });

    if (!config_.enableSpaceTimeCoordination) {
        // Legacy/non-reservation single-step progression
        ++timestep_;
        simulationTimeSeconds_ += config_.timestepSeconds;
        ++metrics_.totalSteps;

        for (const std::size_t idx : order) {
            auto& robot = *robots_[idx];
            if (robot.status() == core::RobotStatus::OutOfBattery ||
                robot.batteryPercentage() <= 0.0) {
                continue;
            }
            if (robot.status() == core::RobotStatus::Blocked) {
                if (!config_.enableAutoReplan || !tryReplan(robot)) {
                    robot.applyIdleBatteryDrain(config_.timestepSeconds, batteryModel_.idleDrainPerSecond);
                    continue;
                }
            }
            if (robot.status() == core::RobotStatus::Moving ||
                robot.status() == core::RobotStatus::Waiting) {
                robot.accumulateMovement(config_.timestepSeconds);
                while (robot.canMoveStep()) {
                    const auto nextOpt = robot.peekNextWaypoint();
                    if (!nextOpt.has_value()) {
                        break;
                    }
                    if (*nextOpt == robot.position()) {
                        robot.commitWaitStep();
                        ++metrics_.waitEvents;
                        continue;
                    }
                    if (!warehouse_.isWalkable(*nextOpt, robot.id())) {
                        if (config_.enableAutoReplan && tryReplan(robot)) {
                            const auto replannedNext = robot.peekNextWaypoint();
                            if (!replannedNext.has_value() ||
                                !warehouse_.moveOccupant(robot.position(), *replannedNext, robot.id())) {
                                robot.markBlocked();
                                ++metrics_.waitEvents;
                                break;
                            }
                            robot.commitStep(*replannedNext, batteryModel_.drainPerCell);
                        } else {
                            robot.markBlocked();
                            ++metrics_.waitEvents;
                            break;
                        }
                    } else {
                        if (!warehouse_.moveOccupant(robot.position(), *nextOpt, robot.id())) {
                            robot.markBlocked();
                            ++metrics_.waitEvents;
                            break;
                        }
                        robot.commitStep(*nextOpt, batteryModel_.drainPerCell);
                    }
                    if (robot.status() != core::RobotStatus::Moving &&
                        robot.status() != core::RobotStatus::Waiting) {
                        break;
                    }
                }
                metrics_.maxWaitingDuration = std::max(metrics_.maxWaitingDuration, robot.waitingSteps());
                continue;
            }

            const bool atCharger = warehouse_.getCell(robot.position()) == core::CellType::ChargingStation;
            if (config_.allowChargingAtStation && atCharger && robot.batteryPercentage() < 100.0) {
                robot.startCharging();
                robot.applyCharging(config_.timestepSeconds, batteryModel_.chargeRatePerSecond);
            } else if (robot.status() == core::RobotStatus::Idle) {
                robot.applyIdleBatteryDrain(config_.timestepSeconds, batteryModel_.idleDrainPerSecond);
            }
        }

        measureStepCollisions(prevPositions);
    } else {
        // Coordinated multi-agent space-time step at [timestep_ -> timestep_ + 1]
        std::vector<core::GridPosition> targetPositions = prevPositions;
        std::vector<bool> plannedWait(n, false);
        std::vector<bool> blockedOrHeld(n, false);
        std::vector<bool> replanNeeded(n, false);

        for (const std::size_t idx : order) {
            auto& robot = *robots_[idx];
            if (robot.status() == core::RobotStatus::OutOfBattery ||
                robot.batteryPercentage() <= 0.0) {
                continue;
            }

            if (robot.status() == core::RobotStatus::Blocked) {
                if (config_.enableAutoReplan && tryReplan(robot)) {
                    // Ready to move on replanned route
                } else {
                    blockedOrHeld[idx] = true;
                    continue;
                }
            }

            if (robot.status() == core::RobotStatus::Moving ||
                robot.status() == core::RobotStatus::Waiting) {
                robot.accumulateMovement(config_.timestepSeconds);
                if (!robot.canMoveStep()) {
                    continue;
                }

                const auto nextOpt = robot.peekNextWaypoint();
                if (!nextOpt.has_value()) {
                    continue;
                }

                if (*nextOpt == prevPositions[idx]) {
                    plannedWait[idx] = true;
                    targetPositions[idx] = prevPositions[idx];
                    continue;
                }

                if (!warehouse_.isTraversable(*nextOpt) || hasUpcomingObstacle(robot)) {
                    // Dynamic obstacle detected ahead along planned route
                    ++metrics_.obstacleDetections;
                    recordEvent(
                        core::SimulationEventType::ObstacleDetected,
                        "Robot #" + std::to_string(robot.id().value) + " detected obstacle ahead",
                        robot.id(),
                        std::nullopt,
                        *nextOpt);
                    if (config_.enableAutoReplan && tryReplan(robot)) {
                        const auto replannedNext = robot.peekNextWaypoint();
                        if (replannedNext.has_value()) {
                            if (*replannedNext == prevPositions[idx]) {
                                plannedWait[idx] = true;
                            } else if (warehouse_.isTraversable(*replannedNext)) {
                                targetPositions[idx] = *replannedNext;
                            } else {
                                blockedOrHeld[idx] = true;
                            }
                        }
                    } else {
                        blockedOrHeld[idx] = true;
                    }
                } else {
                    targetPositions[idx] = *nextOpt;
                }
            }
        }

        // Priority-ordered runtime conflict arbitration (vertex, edge-swap, and fixpoint cascading holds)
        bool changed = true;
        while (changed) {
            changed = false;
            std::unordered_map<core::GridPosition, std::size_t> claimedTargets;

            for (const std::size_t idx : order) {
                if (targetPositions[idx] == prevPositions[idx]) {
                    claimedTargets[prevPositions[idx]] = idx;
                }
            }

            for (const std::size_t idx : order) {
                if (targetPositions[idx] == prevPositions[idx]) {
                    continue;
                }

                bool holdRobot = false;
                const core::GridPosition wanted = targetPositions[idx];

                // 1. Vertex conflict / intersection right-of-way arbitration
                if (claimedTargets.find(wanted) != claimedTargets.end()) {
                    holdRobot = true;
                    if (config_.enableIntersectionPriority && warehouse_.isIntersection(wanted)) {
                        ++metrics_.intersectionArbitrations;
                        recordEvent(
                            core::SimulationEventType::IntersectionArbitrated,
                            "Robot #" + std::to_string(robots_[idx]->id().value) +
                                " yielded at intersection (" + std::to_string(wanted.x) + ", " +
                                std::to_string(wanted.y) + ")",
                            robots_[idx]->id(),
                            std::nullopt,
                            wanted);
                    }
                } else if (config_.enableIntersectionPriority && warehouse_.isIntersection(wanted)) {
                    // Yield if a higher-priority waiting/blocked robot already targets this intersection
                    for (const std::size_t higherIdx : order) {
                        if (higherIdx == idx) {
                            break;
                        }
                        const auto& higherRobot = *robots_[higherIdx];
                        if ((higherRobot.status() == core::RobotStatus::Waiting ||
                             higherRobot.status() == core::RobotStatus::Blocked) &&
                            higherRobot.peekNextWaypoint() == wanted) {
                            holdRobot = true;
                            ++metrics_.intersectionArbitrations;
                            recordEvent(
                                core::SimulationEventType::IntersectionArbitrated,
                                "Robot #" + std::to_string(robots_[idx]->id().value) +
                                    " yielded intersection to higher-priority robot #" +
                                    std::to_string(higherRobot.id().value),
                                robots_[idx]->id(),
                                std::nullopt,
                                wanted);
                            break;
                        }
                    }
                }

                // 2. Head-on edge swap conflict with any other active mover
                if (!holdRobot) {
                    for (const std::size_t otherIdx : order) {
                        if (otherIdx == idx) {
                            continue;
                        }
                        if (targetPositions[otherIdx] == prevPositions[idx] &&
                            wanted == prevPositions[otherIdx] &&
                            targetPositions[otherIdx] != prevPositions[otherIdx]) {
                            // Higher-priority robot already iterated earlier and holds the edge
                            holdRobot = true;
                            break;
                        }
                    }
                }

                if (holdRobot) {
                    targetPositions[idx] = prevPositions[idx];
                    claimedTargets[prevPositions[idx]] = idx;
                    blockedOrHeld[idx] = true;
                    replanNeeded[idx] = true;
                    changed = true;
                } else {
                    claimedTargets[wanted] = idx;
                }
            }
        }

        // Advance simulation clock
        ++timestep_;
        simulationTimeSeconds_ += config_.timestepSeconds;
        ++metrics_.totalSteps;

        // Two-phase atomic occupancy transfer (supports same-tick platoons without false blocking)
        for (std::size_t i = 0; i < n; ++i) {
            if (targetPositions[i] != prevPositions[i]) {
                warehouse_.vacate(prevPositions[i], robots_[i]->id());
            }
        }

        for (std::size_t i = 0; i < n; ++i) {
            auto& robot = *robots_[i];
            if (targetPositions[i] != prevPositions[i]) {
                warehouse_.occupy(targetPositions[i], robot.id());
                robot.commitStep(targetPositions[i], batteryModel_.drainPerCell);
                if (robot.status() == core::RobotStatus::Idle ||
                    robot.status() == core::RobotStatus::OutOfBattery) {
                    reservationTable_.setStationaryHold(robot.id(), robot.position(), timestep_);
                }
            } else if (plannedWait[i]) {
                robot.commitWaitStep();
                ++metrics_.waitEvents;
                if (robot.status() == core::RobotStatus::Idle) {
                    reservationTable_.setStationaryHold(robot.id(), robot.position(), timestep_);
                }
            } else if (blockedOrHeld[i]) {
                if (robot.status() == core::RobotStatus::Blocked) {
                    robot.markBlocked();
                } else {
                    robot.markWaiting();
                }
                ++metrics_.waitEvents;
            } else if (robot.status() == core::RobotStatus::Idle ||
                       robot.status() == core::RobotStatus::Charging) {
                const bool atCharger =
                    warehouse_.getCell(robot.position()) == core::CellType::ChargingStation;
                if (config_.allowChargingAtStation &&
                    atCharger &&
                    robot.batteryPercentage() < 100.0) {
                    robot.startCharging();
                    robot.applyCharging(config_.timestepSeconds, batteryModel_.chargeRatePerSecond);
                } else if (robot.status() == core::RobotStatus::Idle) {
                    robot.applyIdleBatteryDrain(
                        config_.timestepSeconds,
                        batteryModel_.idleDrainPerSecond);
                }
            }

            metrics_.maxWaitingDuration = std::max(metrics_.maxWaitingDuration, robot.waitingSteps());
        }

        reservationTable_.pruneBefore(timestep_);

        // Measure actual collisions and cell congestion from final positions and transitions
        measureStepCollisions(prevPositions);
        updateCongestionMetrics();

        // Replan any robots held back by dynamic arbitration
        if (config_.enableAutoReplan) {
            for (const std::size_t idx : order) {
                if (replanNeeded[idx] && robots_[idx]->destination().has_value()) {
                    tryReplan(*robots_[idx]);
                }
            }
        }

        // Detect and recover from any wait-for cycles or stalled clusters
        detectAndRecoverDeadlocks();
    }

    StepSummary summary = buildStepSummary();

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
            if (yieldResumeDestination_.find(robot->id()) != yieldResumeDestination_.end()) {
                return false;
            }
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

StepSummary SimulationEngine::buildStepSummary() const {
    StepSummary summary;
    summary.timestep = timestep_;
    summary.simulationTimeSeconds = simulationTimeSeconds_;
    summary.metrics = metrics_;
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
            robotPtr->taskUrgency(),
            robotPtr->waitingSteps(),
            robotPtr->remainingWaypoints()
        });
    }

    return summary;
}

} // namespace warehousemind::engine
