#include "warehousemind/tasks/TaskScheduler.hpp"

#include <algorithm>
#include <limits>

namespace warehousemind::tasks {

TaskScheduler::TaskScheduler(SchedulerConfig config)
    : config_(config) {}

OrderId TaskScheduler::createOrder(
    const core::GridPosition& pickupLocation,
    const core::GridPosition& dropOffLocation,
    core::TaskUrgency priority,
    std::uint64_t creationTimestep) {
    const OrderId id{nextOrderId_++};
    const std::size_t idx = orders_.size();
    orders_.emplace_back(id, priority, pickupLocation, dropOffLocation, creationTimestep);
    orderIndexById_[id] = idx;
    return id;
}

bool TaskScheduler::enqueueOrder(OrderId orderId) noexcept {
    Order* order = findOrderMutable(orderId);
    if (order == nullptr) {
        return false;
    }
    return order->markQueued();
}

OrderId TaskScheduler::submitOrder(
    const core::GridPosition& pickupLocation,
    const core::GridPosition& dropOffLocation,
    core::TaskUrgency priority,
    std::uint64_t creationTimestep) {
    const OrderId id = createOrder(pickupLocation, dropOffLocation, priority, creationTimestep);
    enqueueOrder(id);
    return id;
}

Order* TaskScheduler::findOrderMutable(OrderId orderId) noexcept {
    const auto it = orderIndexById_.find(orderId);
    if (it == orderIndexById_.end()) {
        return nullptr;
    }
    return &orders_[it->second];
}

const Order* TaskScheduler::findOrder(OrderId orderId) const noexcept {
    const auto it = orderIndexById_.find(orderId);
    if (it == orderIndexById_.end()) {
        return nullptr;
    }
    return &orders_[it->second];
}

std::optional<OrderId> TaskScheduler::activeOrderForRobot(core::RobotId robotId) const noexcept {
    const auto it = activeOrderByRobot_.find(robotId);
    if (it == activeOrderByRobot_.end()) {
        return std::nullopt;
    }
    return it->second;
}

bool TaskScheduler::isRobotCharging(core::RobotId robotId) const noexcept {
    return chargingTargetByRobot_.find(robotId) != chargingTargetByRobot_.end();
}

std::optional<std::size_t> TaskScheduler::computeStaticPathDistance(
    const world::Warehouse& warehouse,
    const core::GridPosition& from,
    const core::GridPosition& to) const {
    const navigation::PathResult result = spatialPathfinder_.findPath(
        warehouse,
        from,
        to,
        navigation::PathQueryOptions{false, std::nullopt});
    if (!result.succeeded()) {
        return std::nullopt;
    }
    return result.waypoints.size();
}

std::optional<core::GridPosition> TaskScheduler::selectChargingStation(
    const engine::SimulationEngine& engine,
    core::RobotId robotId) const {
    const agents::Robot* robot = engine.findRobot(robotId);
    if (robot == nullptr) {
        return std::nullopt;
    }

    const auto& warehouse = engine.warehouse();
    const std::vector<core::GridPosition> stations =
        warehouse.findCellsOfType(core::CellType::ChargingStation);
    if (stations.empty()) {
        return std::nullopt;
    }

    std::unordered_set<core::GridPosition> claimedStations;
    for (const auto& [otherId, stationPos] : chargingTargetByRobot_) {
        if (otherId != robotId) {
            claimedStations.insert(stationPos);
        }
    }

    std::optional<core::GridPosition> bestUncontested;
    std::size_t bestUncontestedDist = std::numeric_limits<std::size_t>::max();
    std::optional<core::GridPosition> bestFallback;
    std::size_t bestFallbackDist = std::numeric_limits<std::size_t>::max();

    for (const core::GridPosition& station : stations) {
        const auto distOpt = computeStaticPathDistance(warehouse, robot->position(), station);
        if (!distOpt.has_value()) {
            continue;
        }
        const std::size_t dist = *distOpt;
        const auto occupant = warehouse.occupantAt(station);
        const bool occupiedByOther = occupant.has_value() && *occupant != robotId;
        const bool claimedByOther = claimedStations.find(station) != claimedStations.end();

        if (!occupiedByOther && !claimedByOther) {
            if (dist < bestUncontestedDist) {
                bestUncontestedDist = dist;
                bestUncontested = station;
            }
        } else if (dist < bestFallbackDist) {
            bestFallbackDist = dist;
            bestFallback = station;
        }
    }

    return bestUncontested.has_value() ? bestUncontested : bestFallback;
}

std::optional<double> TaskScheduler::estimateRequiredBattery(
    const engine::SimulationEngine& engine,
    const agents::Robot& robot,
    const Order& order) const {
    const auto& warehouse = engine.warehouse();
    const auto toPickupOpt = computeStaticPathDistance(warehouse, robot.position(), order.pickupLocation());
    if (!toPickupOpt.has_value()) {
        return std::nullopt;
    }
    const auto toDropOffOpt =
        computeStaticPathDistance(warehouse, order.pickupLocation(), order.dropOffLocation());
    if (!toDropOffOpt.has_value()) {
        return std::nullopt;
    }

    std::size_t toChargerDist = 0;
    const auto stations = warehouse.findCellsOfType(core::CellType::ChargingStation);
    if (!stations.empty()) {
        std::size_t minCharger = std::numeric_limits<std::size_t>::max();
        for (const auto& st : stations) {
            const auto dOpt = computeStaticPathDistance(warehouse, order.dropOffLocation(), st);
            if (dOpt.has_value() && *dOpt < minCharger) {
                minCharger = *dOpt;
            }
        }
        if (minCharger != std::numeric_limits<std::size_t>::max()) {
            toChargerDist = minCharger;
        }
    }

    const std::size_t totalCells = *toPickupOpt + *toDropOffOpt + toChargerDist;
    const double travelDrain =
        static_cast<double>(totalCells) * engine.batteryModel().drainPerCell;
    return travelDrain + config_.batterySafetyReservePercent;
}

bool TaskScheduler::hasSufficientBatteryForOrder(
    const engine::SimulationEngine& engine,
    const agents::Robot& robot,
    const Order& order) const {
    const auto requiredOpt = estimateRequiredBattery(engine, robot, order);
    if (!requiredOpt.has_value()) {
        return false;
    }
    return robot.batteryPercentage() >= *requiredOpt;
}

void TaskScheduler::handleUnavailableRobots(engine::SimulationEngine& engine) {
    std::vector<core::RobotId> interruptedRobots;
    for (const auto& [robotId, _] : activeOrderByRobot_) {
        const agents::Robot* robot = engine.findRobot(robotId);
        if (robot == nullptr ||
            !robot->isAvailable() ||
            robot->status() == core::RobotStatus::OutOfBattery ||
            robot->batteryPercentage() <= 0.0 ||
            (robot->status() == core::RobotStatus::Blocked &&
             robot->waitingSteps() >= config_.blockedReassignThreshold)) {
            interruptedRobots.push_back(robotId);
        }
    }

    for (const core::RobotId robotId : interruptedRobots) {
        const OrderId orderId = activeOrderByRobot_[robotId];
        Order* order = findOrderMutable(orderId);
        const agents::Robot* robot = engine.findRobot(robotId);

        if (order != nullptr) {
            std::optional<core::GridPosition> handoffPos;
            if (order->status() == OrderStatus::Delivering && robot != nullptr) {
                // Cargo was already picked up; hand off from the disabled robot's location if walkable,
                // otherwise leave at original pickup or adjacent free cell
                if (engine.warehouse().isTraversable(robot->position())) {
                    const auto neighbors = engine.warehouse().getTraversableNeighbors(
                        robot->position(),
                        /*ignoreOccupancy=*/false);
                    if (!neighbors.empty()) {
                        handoffPos = neighbors.front();
                    }
                }
            }
            if (order->requeueForReassignment(handoffPos)) {
                ++ordersReassigned_;
                engine.recordEvent(
                    core::SimulationEventType::OrderReassigned,
                    "Reassigned order #" + std::to_string(order->id().value) +
                        " from unavailable robot #" + std::to_string(robotId.value),
                    robotId,
                    order->id().value);
            }
        }
        engine.cancelRobotTask(robotId);
        activeOrderByRobot_.erase(robotId);
    }

    // Clear charging reservation for robots that became unavailable
    for (auto it = chargingTargetByRobot_.begin(); it != chargingTargetByRobot_.end();) {
        const agents::Robot* robot = engine.findRobot(it->first);
        if (robot == nullptr ||
            !robot->isAvailable() ||
            robot->status() == core::RobotStatus::OutOfBattery) {
            it = chargingTargetByRobot_.erase(it);
        } else {
            ++it;
        }
    }
}

void TaskScheduler::advancePickingToDelivering(engine::SimulationEngine& engine) {
    for (Order& order : orders_) {
        if (order.status() != OrderStatus::Picking || !order.assignedRobot().has_value()) {
            continue;
        }

        const core::RobotId robotId = *order.assignedRobot();
        const agents::Robot* robot = engine.findRobot(robotId);
        if (robot == nullptr || !robot->isAvailable()) {
            continue;
        }

        const auto results = engine.dispatchTasks({
            engine::TaskAssignment{robotId, order.dropOffLocation(), order.priority()}
        });
        if (!results.empty() && results[0].succeeded()) {
            order.startDelivering(engine.currentTimestep());
        }
    }
}

void TaskScheduler::updateChargingRobots(engine::SimulationEngine& engine) {
    for (auto it = chargingTargetByRobot_.begin(); it != chargingTargetByRobot_.end();) {
        const core::RobotId robotId = it->first;
        const core::GridPosition targetStation = it->second;
        const agents::Robot* robot = engine.findRobot(robotId);

        if (robot == nullptr) {
            it = chargingTargetByRobot_.erase(it);
            continue;
        }

        // If the targeted charging station became blocked, reroute to an alternative station
        if (!engine.warehouse().isTraversable(targetStation)) {
            engine.recordEvent(
                core::SimulationEventType::ChargingStationBlocked,
                "Charging station at (" + std::to_string(targetStation.x) + ", " +
                    std::to_string(targetStation.y) + ") blocked for robot #" +
                    std::to_string(robotId.value),
                robotId,
                std::nullopt,
                targetStation);
            engine.cancelRobotTask(robotId);
            it = chargingTargetByRobot_.erase(it);
            const auto altStation = selectChargingStation(engine, robotId);
            if (altStation.has_value()) {
                chargingTargetByRobot_[robotId] = *altStation;
                engine.dispatchTasks({
                    engine::TaskAssignment{robotId, *altStation, core::TaskUrgency::High}
                });
            }
            continue;
        }

        if (robot->position() == targetStation &&
            robot->batteryPercentage() >= config_.chargeTargetPercent) {
            engine.recordEvent(
                core::SimulationEventType::ChargingCompleted,
                "Robot #" + std::to_string(robotId.value) + " finished charging",
                robotId,
                std::nullopt,
                targetStation);
            it = chargingTargetByRobot_.erase(it);
            continue;
        }
        ++it;
    }
}

void TaskScheduler::dispatchChargingForLowBatteryRobots(
    engine::SimulationEngine& engine,
    const std::unordered_set<core::RobotId>& forceChargeRobots) {
    for (const core::RobotId robotId : engine.robotIds()) {
        const agents::Robot* robot = engine.findRobot(robotId);
        if (robot == nullptr || !robot->isAvailable()) {
            continue;
        }
        if (robot->status() == core::RobotStatus::OutOfBattery ||
            robot->batteryPercentage() <= 0.0) {
            continue;
        }
        if (activeOrderByRobot_.find(robotId) != activeOrderByRobot_.end()) {
            continue;
        }
        if (chargingTargetByRobot_.find(robotId) != chargingTargetByRobot_.end()) {
            continue;
        }

        const bool lowBattery =
            robot->batteryPercentage() <= config_.proactiveChargeThresholdPercent;
        const bool rejectedForBattery =
            forceChargeRobots.find(robotId) != forceChargeRobots.end();

        if (!lowBattery && !rejectedForBattery) {
            continue;
        }
        if (robot->status() != core::RobotStatus::Idle) {
            continue;
        }

        const auto stationOpt = selectChargingStation(engine, robotId);
        if (!stationOpt.has_value()) {
            continue;
        }

        chargingTargetByRobot_[robotId] = *stationOpt;
        if (robot->position() != *stationOpt) {
            engine.dispatchTasks({
                engine::TaskAssignment{robotId, *stationOpt, core::TaskUrgency::Normal}
            });
        }
        ++chargingDispatches_;
        engine.recordEvent(
            core::SimulationEventType::ChargingStarted,
            "Dispatched robot #" + std::to_string(robotId.value) + " to charger (" +
                std::to_string(stationOpt->x) + ", " + std::to_string(stationOpt->y) + ")",
            robotId,
            std::nullopt,
            *stationOpt);
    }
}

void TaskScheduler::assignQueuedOrders(
    engine::SimulationEngine& engine,
    std::unordered_set<core::RobotId>& insufficientBatteryRobotsOut) {
    std::vector<Order*> queuedOrders;
    for (Order& order : orders_) {
        if (order.status() == OrderStatus::Queued) {
            queuedOrders.push_back(&order);
        }
    }

    if (queuedOrders.empty()) {
        return;
    }

    // Prioritize by Order priority (descending), then creationTimestep (ascending), then OrderId
    std::sort(
        queuedOrders.begin(),
        queuedOrders.end(),
        [](const Order* a, const Order* b) noexcept {
            if (a->priority() != b->priority()) {
                return static_cast<std::uint8_t>(a->priority()) >
                       static_cast<std::uint8_t>(b->priority());
            }
            if (a->creationTimestep() != b->creationTimestep()) {
                return a->creationTimestep() < b->creationTimestep();
            }
            return a->id().value < b->id().value;
        });

    const auto robotIdList = engine.robotIds();

    for (Order* order : queuedOrders) {
        std::optional<core::RobotId> bestRobot;
        double bestCost = std::numeric_limits<double>::infinity();

        for (const core::RobotId robotId : robotIdList) {
            const agents::Robot* robot = engine.findRobot(robotId);
            if (robot == nullptr || !robot->isAvailable()) {
                continue;
            }
            if (robot->status() != core::RobotStatus::Idle) {
                continue;
            }
            if (activeOrderByRobot_.find(robotId) != activeOrderByRobot_.end()) {
                continue;
            }
            if (chargingTargetByRobot_.find(robotId) != chargingTargetByRobot_.end()) {
                continue;
            }

            const auto distToPickupOpt = computeStaticPathDistance(
                engine.warehouse(),
                robot->position(),
                order->pickupLocation());
            if (!distToPickupOpt.has_value()) {
                continue;
            }

            if (!hasSufficientBatteryForOrder(engine, *robot, *order)) {
                insufficientBatteryRobotsOut.insert(robotId);
                continue;
            }

            const double score =
                static_cast<double>(*distToPickupOpt) +
                config_.workloadPenaltyPerOrder *
                    static_cast<double>(robot->completedOrdersCount()) +
                config_.batteryPenaltyWeight * (100.0 - robot->batteryPercentage());

            if (score < bestCost) {
                bestCost = score;
                bestRobot = robotId;
            }
        }

        if (!bestRobot.has_value()) {
            continue;
        }

        const auto dispatchRes = engine.dispatchTasks({
            engine::TaskAssignment{*bestRobot, order->pickupLocation(), order->priority()}
        });
        if (!dispatchRes.empty() && dispatchRes[0].succeeded()) {
            order->assignTo(*bestRobot, engine.currentTimestep());
            activeOrderByRobot_[*bestRobot] = order->id();
            engine.recordEvent(
                core::SimulationEventType::OrderAssigned,
                "Assigned order #" + std::to_string(order->id().value) +
                    " to robot #" + std::to_string(bestRobot->value),
                *bestRobot,
                order->id().value,
                order->pickupLocation());
        }
    }
}

void TaskScheduler::processOrderArrivals(engine::SimulationEngine& engine) {
    const std::uint64_t currentT = engine.currentTimestep();

    for (Order& order : orders_) {
        if (!order.assignedRobot().has_value()) {
            continue;
        }
        const core::RobotId robotId = *order.assignedRobot();
        const agents::Robot* robot = engine.findRobot(robotId);
        if (robot == nullptr) {
            continue;
        }

        if (order.status() == OrderStatus::Assigned &&
            robot->position() == order.pickupLocation() &&
            !robot->hasNextWaypoint() &&
            robot->status() == core::RobotStatus::Idle) {
            order.startPicking(currentT);
            engine.recordEvent(
                core::SimulationEventType::OrderPickedUp,
                "Robot #" + std::to_string(robotId.value) + " picking order #" +
                    std::to_string(order.id().value),
                robotId,
                order.id().value,
                robot->position());
        } else if (order.status() == OrderStatus::Delivering &&
                   robot->position() == order.dropOffLocation() &&
                   !robot->hasNextWaypoint() &&
                   robot->status() == core::RobotStatus::Idle) {
            order.markCompleted(currentT);
            engine.incrementRobotCompletedOrders(robotId);
            activeOrderByRobot_.erase(robotId);
            engine.recordEvent(
                core::SimulationEventType::OrderCompleted,
                "Completed order #" + std::to_string(order.id().value) + " by robot #" +
                    std::to_string(robotId.value),
                robotId,
                order.id().value,
                robot->position());
        }
    }
}

void TaskScheduler::recordUtilizationStep(const engine::SimulationEngine& engine) {
    const auto ids = engine.robotIds();
    totalRobotSteps_ += ids.size();

    for (const core::RobotId id : ids) {
        const agents::Robot* robot = engine.findRobot(id);
        if (robot == nullptr) {
            continue;
        }
        const bool workingOnOrder = activeOrderByRobot_.find(id) != activeOrderByRobot_.end();
        const bool activelyMoving =
            robot->status() == core::RobotStatus::Moving ||
            robot->status() == core::RobotStatus::Waiting;
        if (workingOnOrder || activelyMoving) {
            ++activeRobotSteps_;
        }
    }
}

engine::StepSummary TaskScheduler::step(engine::SimulationEngine& engine) {
    handleUnavailableRobots(engine);
    updateChargingRobots(engine);
    advancePickingToDelivering(engine);

    std::unordered_set<core::RobotId> insufficientBatteryRobots;
    assignQueuedOrders(engine, insufficientBatteryRobots);
    dispatchChargingForLowBatteryRobots(engine, insufficientBatteryRobots);

    engine::StepSummary summary = engine.step();

    processOrderArrivals(engine);
    recordUtilizationStep(engine);

    return summary;
}

void TaskScheduler::runUntilAllOrdersCompleted(
    engine::SimulationEngine& engine,
    std::size_t maxSteps) {
    for (std::size_t i = 0; i < maxSteps; ++i) {
        const bool allDone = std::all_of(
            orders_.begin(),
            orders_.end(),
            [](const Order& o) noexcept { return o.status() == OrderStatus::Completed; });
        if (allDone) {
            break;
        }
        step(engine);
    }
}

SchedulerStatistics TaskScheduler::statistics(const engine::SimulationEngine& engine) const {
    SchedulerStatistics stats;
    stats.ordersCreated = orders_.size();
    stats.ordersReassigned = ordersReassigned_;
    stats.chargingDispatches = chargingDispatches_;

    double totalCompletionSeconds = 0.0;
    const double dt = engine.config().timestepSeconds;

    for (const Order& order : orders_) {
        if (order.status() == OrderStatus::Completed) {
            ++stats.ordersCompleted;
            if (const auto durOpt = order.completionDurationSteps(); durOpt.has_value()) {
                totalCompletionSeconds += static_cast<double>(*durOpt) * dt;
            }
        } else if (order.status() == OrderStatus::Created ||
                   order.status() == OrderStatus::Queued) {
            ++stats.unassignedOrders;
        }
    }

    if (stats.ordersCompleted > 0) {
        stats.averageCompletionTime =
            totalCompletionSeconds / static_cast<double>(stats.ordersCompleted);
    }

    if (totalRobotSteps_ > 0) {
        stats.robotUtilization =
            static_cast<double>(activeRobotSteps_) / static_cast<double>(totalRobotSteps_);
    }

    const auto ids = engine.robotIds();
    if (!ids.empty()) {
        std::size_t totalDistance = 0;
        for (const core::RobotId id : ids) {
            if (const auto* r = engine.findRobot(id)) {
                totalDistance += r->totalCellsTraveled();
            }
        }
        stats.averageDistanceTravelled =
            static_cast<double>(totalDistance) / static_cast<double>(ids.size());
    }

    return stats;
}

} // namespace warehousemind::tasks
