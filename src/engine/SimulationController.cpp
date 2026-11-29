#include "warehousemind/engine/SimulationController.hpp"

#include "warehousemind/navigation/AStarPathfinder.hpp"

#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>

namespace warehousemind::engine {

SimulationController::SimulationController(
    world::WarehouseConfig warehouseConfig,
    core::SimulationConfig simConfig,
    core::BatteryModel batteryModel,
    tasks::SchedulerConfig schedulerConfig)
    : initialWarehouseConfig_(std::move(warehouseConfig)),
      simConfig_(simConfig),
      batteryModel_(batteryModel),
      schedulerConfig_(schedulerConfig) {
    if (!initialWarehouseConfig_.isValid()) {
        throw std::invalid_argument("Invalid WarehouseConfig passed to SimulationController.");
    }
    rebuildLocked();
}

std::unique_ptr<SimulationController> SimulationController::fromMapFile(
    const std::filesystem::path& path,
    core::SimulationConfig simConfig,
    core::BatteryModel batteryModel,
    tasks::SchedulerConfig schedulerConfig) {
    std::string error;
    const auto cfgOpt = world::WarehouseConfig::fromFile(path, &error);
    if (!cfgOpt.has_value()) {
        throw std::runtime_error(error.empty() ? "Failed to load warehouse map file." : error);
    }
    auto controller = std::make_unique<SimulationController>(
        *cfgOpt, simConfig, batteryModel, schedulerConfig);
    controller->activeScenario_ = "standard_30x30";
    return controller;
}

std::unique_ptr<SimulationController> SimulationController::fromAsciiLines(
    const std::vector<std::string>& lines,
    core::SimulationConfig simConfig,
    core::BatteryModel batteryModel,
    tasks::SchedulerConfig schedulerConfig) {
    std::string error;
    const auto cfgOpt = world::WarehouseConfig::fromAsciiLines(lines, &error);
    if (!cfgOpt.has_value()) {
        throw std::invalid_argument(error.empty() ? "Failed to parse warehouse ASCII layout." : error);
    }
    return std::make_unique<SimulationController>(*cfgOpt, simConfig, batteryModel, schedulerConfig);
}

std::vector<std::string> SimulationController::availableScenarios() {
    return {
        "standard_30x30",
        "high_density_20",
        "bottleneck_crossroads",
        "charging_stress"
    };
}

void SimulationController::rebuildLocked() {
    engine_ = std::make_unique<SimulationEngine>(
        world::Warehouse(initialWarehouseConfig_),
        std::make_unique<navigation::AStarPathfinder>(),
        simConfig_,
        batteryModel_);
    scheduler_ = std::make_unique<tasks::TaskScheduler>(schedulerConfig_);
    runState_ = SimulationRunState::Idle;
    orderArrivalAccumulator_ = 0.0;
    blockedChargers_.clear();
}

void SimulationController::loadWarehouseConfig(const world::WarehouseConfig& config) {
    if (!config.isValid()) {
        throw std::invalid_argument("Invalid WarehouseConfig.");
    }
    std::lock_guard<std::mutex> lock(mutex_);
    initialWarehouseConfig_ = config;
    activeScenario_ = "custom";
    fleetSpeed_ = 1.0;
    orderArrivalRatePerStep_ = 0.0;
    rebuildLocked();
}

void SimulationController::loadWarehouseFromFile(const std::filesystem::path& path) {
    std::string error;
    const auto cfgOpt = world::WarehouseConfig::fromFile(path, &error);
    if (!cfgOpt.has_value()) {
        throw std::runtime_error(error.empty() ? "Failed to load warehouse map file." : error);
    }
    loadWarehouseConfig(*cfgOpt);
    std::lock_guard<std::mutex> lock(mutex_);
    activeScenario_ = "standard_30x30";
}

void SimulationController::loadWarehouseFromAscii(const std::vector<std::string>& lines) {
    std::string error;
    const auto cfgOpt = world::WarehouseConfig::fromAsciiLines(lines, &error);
    if (!cfgOpt.has_value()) {
        throw std::invalid_argument(error.empty() ? "Invalid ASCII warehouse layout." : error);
    }
    loadWarehouseConfig(*cfgOpt);
}

void SimulationController::loadScenario(
    const std::string& scenarioName,
    const std::filesystem::path& defaultMapPath) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto load30x30 = [&]() -> world::WarehouseConfig {
        if (!defaultMapPath.empty() && std::filesystem::exists(defaultMapPath)) {
            std::string err;
            if (auto cfg = world::WarehouseConfig::fromFile(defaultMapPath, &err)) {
                return *cfg;
            }
        }
        return world::WarehouseConfig::createEmpty(30, 30, true);
    };

    simConfig_ = core::SimulationConfig{};
    batteryModel_ = core::BatteryModel{};
    schedulerConfig_ = tasks::SchedulerConfig{};
    fleetSpeed_ = 1.0;
    orderArrivalRatePerStep_ = 0.0;

    if (scenarioName == "standard_30x30") {
        initialWarehouseConfig_ = load30x30();
        activeScenario_ = scenarioName;
        rebuildLocked();
        const std::vector<core::GridPosition> starts{
            {3, 3}, {12, 3}, {22, 3}, {6, 16}, {18, 21}, {25, 26}
        };
        for (const auto& pos : starts) {
            if (engine_->warehouse().isWalkable(pos)) {
                static_cast<void>(engine_->spawnRobot(pos, fleetSpeed_, 100.0));
            }
        }
        orderArrivalRatePerStep_ = 0.25;
        generateOrdersLocked(4, 101);
        return;
    }

    if (scenarioName == "high_density_20") {
        initialWarehouseConfig_ = load30x30();
        activeScenario_ = scenarioName;
        rebuildLocked();
        std::size_t spawned = 0;
        const auto& wh = engine_->warehouse();
        for (int y = 2; y < wh.height() - 2 && spawned < 20; y += 3) {
            for (int x = 2; x < wh.width() - 2 && spawned < 20; x += 4) {
                const core::GridPosition pos{x, y};
                if (wh.isWalkable(pos)) {
                    if (engine_->spawnRobot(pos, fleetSpeed_, 100.0).has_value()) {
                        ++spawned;
                    }
                }
            }
        }
        orderArrivalRatePerStep_ = 0.6;
        generateOrdersLocked(12, 202);
        return;
    }

    if (scenarioName == "bottleneck_crossroads") {
        const auto cfgOpt = world::WarehouseConfig::fromAsciiLines({
            "###################",
            "#CC....#...#....DD#",
            "#......#...#......#",
            "#..PP.........DD..#",
            "#......#...#......#",
            "####.###...###.####",
            "#.................#",
            "#..SS..#...#..SS..#",
            "#..SS.........SS..#",
            "#..SS..#...#..SS..#",
            "#.................#",
            "####.###...###.####",
            "#..PP.........CC..#",
            "#.................#",
            "###################"
        });
        initialWarehouseConfig_ = *cfgOpt;
        activeScenario_ = scenarioName;
        rebuildLocked();
        const std::vector<core::GridPosition> starts{
            {2, 2}, {16, 2}, {2, 6}, {16, 6}, {2, 10}, {16, 10}, {8, 6}, {10, 10}
        };
        for (const auto& pos : starts) {
            if (engine_->warehouse().isWalkable(pos)) {
                static_cast<void>(engine_->spawnRobot(pos, fleetSpeed_, 100.0));
            }
        }
        orderArrivalRatePerStep_ = 0.4;
        generateOrdersLocked(6, 303);
        return;
    }

    if (scenarioName == "charging_stress") {
        const auto cfgOpt = world::WarehouseConfig::fromAsciiLines({
            "###############",
            "#C...........C#",
            "#..PP.....DD..#",
            "#..SS..S..SS..#",
            "#..SS..S..SS..#",
            "#.............#",
            "#..SS..S..SS..#",
            "#..SS..S..SS..#",
            "#..PP.....DD..#",
            "#.............#",
            "###############"
        });
        initialWarehouseConfig_ = *cfgOpt;
        batteryModel_.drainPerCell = 1.6;
        batteryModel_.chargeRatePerSecond = 14.0;
        batteryModel_.lowBatteryThreshold = 25.0;
        schedulerConfig_.proactiveChargeThresholdPercent = 30.0;
        schedulerConfig_.chargeTargetPercent = 90.0;
        activeScenario_ = scenarioName;
        rebuildLocked();
        const std::vector<std::pair<core::GridPosition, double>> starts{
            {{2, 1}, 24.0},
            {{12, 1}, 28.0},
            {{5, 5}, 45.0},
            {{9, 5}, 65.0},
            {{3, 9}, 85.0},
            {{11, 9}, 95.0}
        };
        for (const auto& [pos, bat] : starts) {
            if (engine_->warehouse().isWalkable(pos)) {
                static_cast<void>(engine_->spawnRobot(pos, fleetSpeed_, bat));
            }
        }
        orderArrivalRatePerStep_ = 0.35;
        generateOrdersLocked(5, 404);
        return;
    }

    throw std::invalid_argument("Unknown scenario '" + scenarioName + "'.");
}

core::RobotId SimulationController::spawnRobot(
    const core::GridPosition& position,
    double movementSpeed,
    double initialBatteryPercentage) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!engine_->warehouse().isInside(position)) {
        throw std::invalid_argument("Robot spawn position is out of warehouse bounds.");
    }
    if (!engine_->warehouse().isTraversable(position)) {
        throw std::invalid_argument("Robot spawn position is not traversable.");
    }
    if (engine_->warehouse().isOccupied(position)) {
        throw std::invalid_argument("Robot spawn position is already occupied.");
    }

    const auto idOpt = engine_->spawnRobot(position, movementSpeed, initialBatteryPercentage);
    if (!idOpt.has_value()) {
        throw std::invalid_argument("Invalid robot spawn parameters (speed/battery).");
    }
    return *idOpt;
}

bool SimulationController::setRobotAvailable(core::RobotId robotId, bool available) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (engine_->findRobot(robotId) == nullptr) {
        throw std::invalid_argument("Unknown robot ID.");
    }
    return engine_->setRobotAvailable(robotId, available);
}

bool SimulationController::setRobotSpeed(core::RobotId robotId, double movementSpeed) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (engine_->findRobot(robotId) == nullptr) {
        throw std::invalid_argument("Unknown robot ID.");
    }
    return engine_->setRobotSpeed(robotId, movementSpeed);
}

void SimulationController::setAllRobotsSpeed(double movementSpeed) {
    std::lock_guard<std::mutex> lock(mutex_);
    engine_->setAllRobotsSpeed(movementSpeed);
    fleetSpeed_ = movementSpeed;
}

std::size_t SimulationController::setFleetSize(std::size_t targetCount) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::size_t currentCount = engine_->robotCount();

    if (targetCount > currentCount) {
        std::size_t needed = targetCount - currentCount;
        const auto& wh = engine_->warehouse();
        for (int y = 1; y < wh.height() - 1 && needed > 0; ++y) {
            for (int x = 1; x < wh.width() - 1 && needed > 0; ++x) {
                const core::GridPosition pos{x, y};
                if (wh.getCell(pos) == core::CellType::Empty && !wh.isOccupied(pos)) {
                    if (engine_->spawnRobot(pos, fleetSpeed_, 100.0).has_value()) {
                        --needed;
                    }
                }
            }
        }
    } else if (targetCount < currentCount) {
        auto ids = engine_->robotIds();
        std::reverse(ids.begin(), ids.end());
        std::size_t toRemove = currentCount - targetCount;
        for (const core::RobotId id : ids) {
            if (toRemove == 0) {
                break;
            }
            const auto* robot = engine_->findRobot(id);
            if (robot != nullptr && !robot->hasActiveTask()) {
                if (engine_->removeIdleRobot(id)) {
                    --toRemove;
                }
            }
        }
    }

    return engine_->robotCount();
}

bool SimulationController::placeTemporaryObstacle(const core::GridPosition& position) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!engine_->warehouse().isInside(position)) {
        throw std::invalid_argument("Obstacle position is out of warehouse bounds.");
    }
    return engine_->placeTemporaryObstacle(position);
}

bool SimulationController::removeTemporaryObstacle(const core::GridPosition& position) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!engine_->warehouse().isInside(position)) {
        throw std::invalid_argument("Obstacle position is out of warehouse bounds.");
    }
    return engine_->removeTemporaryObstacle(position);
}

std::size_t SimulationController::spawnRandomTemporaryObstacles(
    std::size_t count,
    std::uint32_t seed) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto& wh = engine_->warehouse();
    std::vector<core::GridPosition> candidates;
    for (int y = 1; y < wh.height() - 1; ++y) {
        for (int x = 1; x < wh.width() - 1; ++x) {
            const core::GridPosition pos{x, y};
            if (wh.getCell(pos) == core::CellType::Empty && !wh.isOccupied(pos)) {
                candidates.push_back(pos);
            }
        }
    }
    if (candidates.empty()) {
        return 0;
    }

    std::mt19937 rng(seed + static_cast<std::uint32_t>(engine_->currentTimestep()));
    std::shuffle(candidates.begin(), candidates.end(), rng);

    std::size_t placed = 0;
    for (std::size_t i = 0; i < candidates.size() && placed < count; ++i) {
        if (engine_->placeTemporaryObstacle(candidates[i])) {
            ++placed;
        }
    }
    return placed;
}

std::size_t SimulationController::clearTemporaryObstacles() {
    std::lock_guard<std::mutex> lock(mutex_);
    blockedChargers_.clear();
    return engine_->clearTemporaryObstacles();
}

std::size_t SimulationController::disableAisleRow(int rowY) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto& wh = engine_->warehouse();
    if (rowY <= 0 || rowY >= wh.height() - 1) {
        throw std::invalid_argument("Aisle row index is out of interior warehouse bounds.");
    }
    std::size_t placed = 0;
    for (int x = 1; x < wh.width() - 1; ++x) {
        const core::GridPosition pos{x, rowY};
        if (wh.getCell(pos) == core::CellType::Empty && !wh.isOccupied(pos)) {
            if (engine_->placeTemporaryObstacle(pos)) {
                ++placed;
            }
        }
    }
    return placed;
}

std::size_t SimulationController::enableAisleRow(int rowY) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto& wh = engine_->warehouse();
    if (rowY <= 0 || rowY >= wh.height() - 1) {
        throw std::invalid_argument("Aisle row index is out of interior warehouse bounds.");
    }
    std::size_t removed = 0;
    for (int x = 1; x < wh.width() - 1; ++x) {
        const core::GridPosition pos{x, rowY};
        if (wh.getCell(pos) == core::CellType::TemporaryObstacle) {
            if (engine_->removeTemporaryObstacle(pos)) {
                ++removed;
            }
        }
    }
    return removed;
}

std::optional<core::GridPosition> SimulationController::blockChargingStation(
    std::optional<core::GridPosition> position) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto& wh = engine_->warehouse();

    if (position.has_value()) {
        if (wh.getCell(*position) != core::CellType::ChargingStation) {
            throw std::invalid_argument("Target position is not an active ChargingStation.");
        }
        if (engine_->placeTemporaryObstacle(*position)) {
            blockedChargers_.push_back(*position);
            engine_->recordEvent(
                core::SimulationEventType::ChargingStationBlocked,
                "Blocked charging station at (" + std::to_string(position->x) + ", " +
                    std::to_string(position->y) + ")",
                std::nullopt,
                std::nullopt,
                *position);
            return *position;
        }
        return std::nullopt;
    }

    const auto stations = wh.findCellsOfType(core::CellType::ChargingStation);
    for (const core::GridPosition& st : stations) {
        if (!wh.isOccupied(st) && engine_->placeTemporaryObstacle(st)) {
            blockedChargers_.push_back(st);
            engine_->recordEvent(
                core::SimulationEventType::ChargingStationBlocked,
                "Simulated blocked charging station at (" + std::to_string(st.x) + ", " +
                    std::to_string(st.y) + ")",
                std::nullopt,
                std::nullopt,
                st);
            return st;
        }
    }
    return std::nullopt;
}

std::size_t SimulationController::unblockChargingStations() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::size_t unblocked = 0;
    for (const core::GridPosition& pos : blockedChargers_) {
        if (engine_->removeTemporaryObstacle(pos)) {
            ++unblocked;
        }
    }
    blockedChargers_.clear();
    return unblocked;
}

void SimulationController::validateOrderLocationsLocked(
    const core::GridPosition& pickup,
    const core::GridPosition& dropOff) const {
    const auto& wh = engine_->warehouse();
    if (!wh.isInside(pickup) || !wh.isTraversable(pickup)) {
        throw std::invalid_argument("Order pickup location is invalid or non-traversable.");
    }
    if (!wh.isInside(dropOff) || !wh.isTraversable(dropOff)) {
        throw std::invalid_argument("Order drop-off location is invalid or non-traversable.");
    }
}

tasks::OrderId SimulationController::createOrder(
    const core::GridPosition& pickupLocation,
    const core::GridPosition& dropOffLocation,
    core::TaskUrgency priority) {
    std::lock_guard<std::mutex> lock(mutex_);
    validateOrderLocationsLocked(pickupLocation, dropOffLocation);
    const auto id = scheduler_->createOrder(
        pickupLocation,
        dropOffLocation,
        priority,
        engine_->currentTimestep());
    engine_->recordEvent(
        core::SimulationEventType::OrderCreated,
        "Created order #" + std::to_string(id.value),
        std::nullopt,
        id.value,
        pickupLocation);
    return id;
}

bool SimulationController::enqueueOrder(tasks::OrderId orderId) {
    std::lock_guard<std::mutex> lock(mutex_);
    return scheduler_->enqueueOrder(orderId);
}

tasks::OrderId SimulationController::submitOrder(
    const core::GridPosition& pickupLocation,
    const core::GridPosition& dropOffLocation,
    core::TaskUrgency priority) {
    std::lock_guard<std::mutex> lock(mutex_);
    validateOrderLocationsLocked(pickupLocation, dropOffLocation);
    const auto id = scheduler_->submitOrder(
        pickupLocation,
        dropOffLocation,
        priority,
        engine_->currentTimestep());
    engine_->recordEvent(
        core::SimulationEventType::OrderCreated,
        std::string(priority == core::TaskUrgency::Critical ? "Emergency order #" : "Submitted order #") +
            std::to_string(id.value),
        std::nullopt,
        id.value,
        pickupLocation);
    return id;
}

std::vector<tasks::OrderId> SimulationController::generateOrdersLocked(
    std::size_t count,
    std::uint32_t seed,
    std::optional<core::TaskUrgency> fixedPriority) {
    const auto& wh = engine_->warehouse();

    std::vector<core::GridPosition> pickups = wh.findCellsOfType(core::CellType::PickupStation);
    std::vector<core::GridPosition> dropOffs = wh.findCellsOfType(core::CellType::DropOffStation);

    if (pickups.empty() || dropOffs.empty()) {
        std::vector<core::GridPosition> traversable;
        for (int y = 0; y < wh.height(); ++y) {
            for (int x = 0; x < wh.width(); ++x) {
                const core::GridPosition pos{x, y};
                if (wh.isTraversable(pos)) {
                    traversable.push_back(pos);
                }
            }
        }
        if (pickups.empty()) {
            pickups = traversable;
        }
        if (dropOffs.empty()) {
            dropOffs = traversable;
        }
    }

    if (pickups.empty() || dropOffs.empty()) {
        throw std::runtime_error("Warehouse has no traversable cells for order generation.");
    }

    std::mt19937 rng(seed + static_cast<std::uint32_t>(engine_->currentTimestep()));
    std::uniform_int_distribution<std::size_t> pickupDist(0, pickups.size() - 1);
    std::uniform_int_distribution<std::size_t> dropOffDist(0, dropOffs.size() - 1);
    std::uniform_int_distribution<int> priorityDist(0, 3);

    std::vector<tasks::OrderId> createdIds;
    createdIds.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        const core::GridPosition pickup = pickups[pickupDist(rng)];
        core::GridPosition dropOff = dropOffs[dropOffDist(rng)];
        if (dropOff == pickup && dropOffs.size() > 1) {
            dropOff = dropOffs[(dropOffDist(rng) + 1) % dropOffs.size()];
        }
        const auto priority =
            fixedPriority.value_or(static_cast<core::TaskUrgency>(priorityDist(rng)));
        const auto oid = scheduler_->submitOrder(
            pickup,
            dropOff,
            priority,
            engine_->currentTimestep());
        engine_->recordEvent(
            core::SimulationEventType::OrderCreated,
            std::string(priority == core::TaskUrgency::Critical ? "Emergency order #" : "Generated order #") +
                std::to_string(oid.value),
            std::nullopt,
            oid.value,
            pickup);
        createdIds.push_back(oid);
    }

    return createdIds;
}

tasks::OrderId SimulationController::spawnEmergencyOrder(std::uint32_t seed) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto ids = generateOrdersLocked(1, seed, core::TaskUrgency::Critical);
    return ids.front();
}

std::vector<tasks::OrderId> SimulationController::generateOrders(
    std::size_t count,
    std::uint32_t seed) {
    std::lock_guard<std::mutex> lock(mutex_);
    return generateOrdersLocked(count, seed);
}

void SimulationController::setOrderArrivalRate(double ordersPerStep) {
    if (!std::isfinite(ordersPerStep) || ordersPerStep < 0.0 || ordersPerStep > 5.0) {
        throw std::invalid_argument("orderArrivalRate must be within [0.0, 5.0].");
    }
    std::lock_guard<std::mutex> lock(mutex_);
    orderArrivalRatePerStep_ = ordersPerStep;
}

void SimulationController::processAutoOrderArrivalsLocked() {
    if (orderArrivalRatePerStep_ <= 0.0) {
        return;
    }
    // Cap queued backlog to keep runs bounded cleanly
    const auto stats = scheduler_->statistics(*engine_);
    if (stats.unassignedOrders >= 40) {
        return;
    }
    orderArrivalAccumulator_ += orderArrivalRatePerStep_;
    while (orderArrivalAccumulator_ >= 1.0 - 1e-9) {
        orderArrivalAccumulator_ -= 1.0;
        static_cast<void>(generateOrdersLocked(1, autoOrderSeed_++));
    }
}

void SimulationController::start() {
    std::lock_guard<std::mutex> lock(mutex_);
    runState_ = SimulationRunState::Running;
}

void SimulationController::pause() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (runState_ == SimulationRunState::Running) {
        runState_ = SimulationRunState::Paused;
    }
}

void SimulationController::resume() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (runState_ == SimulationRunState::Paused || runState_ == SimulationRunState::Idle) {
        runState_ = SimulationRunState::Running;
    }
}

void SimulationController::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    rebuildLocked();
}

StepSummary SimulationController::step() {
    std::lock_guard<std::mutex> lock(mutex_);
    processAutoOrderArrivalsLocked();
    return scheduler_->step(*engine_);
}

std::vector<StepSummary> SimulationController::stepN(std::size_t steps) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<StepSummary> summaries;
    summaries.reserve(steps);
    for (std::size_t i = 0; i < steps; ++i) {
        processAutoOrderArrivalsLocked();
        summaries.push_back(scheduler_->step(*engine_));
    }
    return summaries;
}

SimulationRunState SimulationController::runState() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return runState_;
}

std::uint64_t SimulationController::currentTimestep() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return engine_->currentTimestep();
}

double SimulationController::currentTimeSeconds() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return engine_->currentTimeSeconds();
}

std::vector<RobotStateSnapshot> SimulationController::buildRobotStatesLocked() const {
    std::vector<RobotStateSnapshot> states;
    const auto ids = engine_->robotIds();
    states.reserve(ids.size());

    for (const core::RobotId id : ids) {
        const auto* robot = engine_->findRobot(id);
        if (robot == nullptr) {
            continue;
        }
        const auto routeSpan = robot->currentRoute();
        states.push_back(RobotStateSnapshot{
            robot->id(),
            robot->position(),
            robot->destination(),
            robot->batteryPercentage(),
            robot->movementSpeed(),
            robot->status(),
            robot->taskUrgency(),
            robot->waitingSteps(),
            robot->remainingWaypoints(),
            robot->totalCellsTraveled(),
            robot->completedOrdersCount(),
            robot->isAvailable(),
            std::vector<core::GridPosition>(routeSpan.begin(), routeSpan.end())
        });
    }

    return states;
}

WarehouseStateSnapshot SimulationController::buildWarehouseStateLocked() const {
    const auto& wh = engine_->warehouse();
    WarehouseStateSnapshot snap;
    snap.width = wh.width();
    snap.height = wh.height();
    snap.rows.reserve(static_cast<std::size_t>(wh.height()));

    for (int y = 0; y < wh.height(); ++y) {
        std::string row;
        row.reserve(static_cast<std::size_t>(wh.width()));
        for (int x = 0; x < wh.width(); ++x) {
            const core::GridPosition pos{x, y};
            const auto cell = wh.getCell(pos).value_or(core::CellType::Empty);
            row.push_back(core::cellTypeToChar(cell));
        }
        snap.rows.push_back(std::move(row));
    }

    std::vector<std::pair<core::GridPosition, core::RobotId>> robotMarkers;
    for (const core::RobotId id : engine_->robotIds()) {
        if (const auto* r = engine_->findRobot(id)) {
            robotMarkers.emplace_back(r->position(), id);
        }
    }
    snap.ascii = wh.toAscii(robotMarkers);
    snap.pickupStations = wh.findCellsOfType(core::CellType::PickupStation);
    snap.dropOffStations = wh.findCellsOfType(core::CellType::DropOffStation);
    snap.chargingStations = wh.findCellsOfType(core::CellType::ChargingStation);
    snap.temporaryObstacles = wh.findCellsOfType(core::CellType::TemporaryObstacle);

    for (const auto& [pos, traffic] : engine_->congestedCells()) {
        snap.congestedCells.push_back(CongestedCellSnapshot{pos, traffic});
    }
    return snap;
}

std::vector<OrderStateSnapshot> SimulationController::buildOrdersLocked() const {
    const auto& orders = scheduler_->orders();
    std::vector<OrderStateSnapshot> snapshots;
    snapshots.reserve(orders.size());

    for (const auto& o : orders) {
        snapshots.push_back(OrderStateSnapshot{
            o.id(),
            o.priority(),
            o.pickupLocation(),
            o.dropOffLocation(),
            o.creationTimestep(),
            o.status(),
            o.assignedRobot(),
            o.reassignmentCount(),
            o.completionDurationSteps()
        });
    }
    return snapshots;
}

PerformanceMetricsSnapshot SimulationController::buildMetricsLocked() const {
    return PerformanceMetricsSnapshot{
        engine_->metrics(),
        scheduler_->statistics(*engine_)
    };
}

std::vector<RobotStateSnapshot> SimulationController::getRobotStates() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return buildRobotStatesLocked();
}

WarehouseStateSnapshot SimulationController::getWarehouseState() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return buildWarehouseStateLocked();
}

std::vector<OrderStateSnapshot> SimulationController::getOrders() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return buildOrdersLocked();
}

PerformanceMetricsSnapshot SimulationController::getMetrics() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return buildMetricsLocked();
}

std::vector<core::SimulationEvent> SimulationController::getEvents(std::size_t limit) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return engine_->eventLog().recent(limit);
}

FullSimulationSnapshot SimulationController::getFullSnapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return FullSimulationSnapshot{
        runState_,
        engine_->currentTimestep(),
        engine_->currentTimeSeconds(),
        fleetSpeed_,
        orderArrivalRatePerStep_,
        activeScenario_,
        buildWarehouseStateLocked(),
        buildRobotStatesLocked(),
        buildOrdersLocked(),
        buildMetricsLocked(),
        engine_->eventLog().recent(60)
    };
}

} // namespace warehousemind::engine
