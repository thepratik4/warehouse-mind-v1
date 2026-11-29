#include "warehousemind/engine/SimulationController.hpp"

#include "warehousemind/navigation/AStarPathfinder.hpp"

#include <random>
#include <sstream>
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
    return std::make_unique<SimulationController>(*cfgOpt, simConfig, batteryModel, schedulerConfig);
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

void SimulationController::rebuildLocked() {
    engine_ = std::make_unique<SimulationEngine>(
        world::Warehouse(initialWarehouseConfig_),
        std::make_unique<navigation::AStarPathfinder>(),
        simConfig_,
        batteryModel_);
    scheduler_ = std::make_unique<tasks::TaskScheduler>(schedulerConfig_);
    runState_ = SimulationRunState::Idle;
}

void SimulationController::loadWarehouseConfig(const world::WarehouseConfig& config) {
    if (!config.isValid()) {
        throw std::invalid_argument("Invalid WarehouseConfig.");
    }
    std::lock_guard<std::mutex> lock(mutex_);
    initialWarehouseConfig_ = config;
    rebuildLocked();
}

void SimulationController::loadWarehouseFromFile(const std::filesystem::path& path) {
    std::string error;
    const auto cfgOpt = world::WarehouseConfig::fromFile(path, &error);
    if (!cfgOpt.has_value()) {
        throw std::runtime_error(error.empty() ? "Failed to load warehouse map file." : error);
    }
    loadWarehouseConfig(*cfgOpt);
}

void SimulationController::loadWarehouseFromAscii(const std::vector<std::string>& lines) {
    std::string error;
    const auto cfgOpt = world::WarehouseConfig::fromAsciiLines(lines, &error);
    if (!cfgOpt.has_value()) {
        throw std::invalid_argument(error.empty() ? "Invalid ASCII warehouse layout." : error);
    }
    loadWarehouseConfig(*cfgOpt);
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
    return scheduler_->createOrder(
        pickupLocation,
        dropOffLocation,
        priority,
        engine_->currentTimestep());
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
    return scheduler_->submitOrder(
        pickupLocation,
        dropOffLocation,
        priority,
        engine_->currentTimestep());
}

std::vector<tasks::OrderId> SimulationController::generateOrders(
    std::size_t count,
    std::uint32_t seed) {
    std::lock_guard<std::mutex> lock(mutex_);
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
        const auto priority = static_cast<core::TaskUrgency>(priorityDist(rng));
        createdIds.push_back(scheduler_->submitOrder(
            pickup,
            dropOff,
            priority,
            engine_->currentTimestep()));
    }

    return createdIds;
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
    return scheduler_->step(*engine_);
}

std::vector<StepSummary> SimulationController::stepN(std::size_t steps) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<StepSummary> summaries;
    summaries.reserve(steps);
    for (std::size_t i = 0; i < steps; ++i) {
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

FullSimulationSnapshot SimulationController::getFullSnapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return FullSimulationSnapshot{
        runState_,
        engine_->currentTimestep(),
        engine_->currentTimeSeconds(),
        buildWarehouseStateLocked(),
        buildRobotStatesLocked(),
        buildOrdersLocked(),
        buildMetricsLocked()
    };
}

} // namespace warehousemind::engine
