#pragma once

#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/SimulationEngine.hpp"
#include "warehousemind/navigation/AStarPathfinder.hpp"
#include "warehousemind/tasks/Order.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace warehousemind::tasks {

/**
 * @brief Configurable heuristics and battery safety policies for TaskScheduler.
 */
struct SchedulerConfig {
    double batterySafetyReservePercent{2.0}; ///< Minimum buffer retained after delivery + charger return.
    double proactiveChargeThresholdPercent{25.0}; ///< Idle robots at or below this seek charging.
    double chargeTargetPercent{95.0};        ///< Target charge level before resuming order acceptance.
    double workloadPenaltyPerOrder{2.0};     ///< Cost penalty per completed order for load balancing.
    double batteryPenaltyWeight{0.05};       ///< Small penalty favoring fuller batteries on ties.
    std::uint64_t blockedReassignThreshold{8}; ///< Steps blocked before an order is reassigned.
};

/**
 * @brief Live performance and operational statistics derived from actual simulation data.
 */
struct SchedulerStatistics {
    std::size_t ordersCreated{0};
    std::size_t ordersCompleted{0};
    double averageCompletionTime{0.0};    ///< Mean (completedTimestep - creationTimestep) * dt in seconds.
    double robotUtilization{0.0};         ///< Fraction of robot-timesteps spent actively executing orders.
    double averageDistanceTravelled{0.0}; ///< Mean grid cells traveled across all robots.
    std::size_t unassignedOrders{0};      ///< Orders currently in Created or Queued state.
    std::size_t ordersReassigned{0};      ///< Count of automatic reassignments due to unavailable robots.
    std::size_t chargingDispatches{0};    ///< Count of trips initiated to a ChargingStation.
};

/**
 * @brief Autonomous warehouse order dispatcher and fleet task scheduler.
 *
 * Manages the Order lifecycle (Created -> Queued -> Assigned -> Picking -> Delivering -> Completed),
 * selects the best available robot considering distance to pickup, availability, existing
 * workload, battery sufficiency, and order priority, handles charging station selection,
 * and automatically reassigns orders if an assigned robot becomes unavailable.
 */
class TaskScheduler {
public:
    explicit TaskScheduler(SchedulerConfig config = {});

    /**
     * @brief Creates an Order in the Created state without immediately queueing it.
     * @throws std::invalid_argument if pickup or drop-off is out of bounds/non-traversable when validated later,
     *         or if pickup == dropOff? (Same-cell orders are allowed cleanly.)
     */
    [[nodiscard]] OrderId createOrder(
        const core::GridPosition& pickupLocation,
        const core::GridPosition& dropOffLocation,
        core::TaskUrgency priority,
        std::uint64_t creationTimestep);

    /**
     * @brief Transitions a Created order into Queued.
     */
    bool enqueueOrder(OrderId orderId) noexcept;

    /**
     * @brief Convenience method that creates an order and immediately queues it.
     */
    [[nodiscard]] OrderId submitOrder(
        const core::GridPosition& pickupLocation,
        const core::GridPosition& dropOffLocation,
        core::TaskUrgency priority,
        std::uint64_t creationTimestep);

    /**
     * @brief Estimates the minimum battery percentage required for robot to pick up,
     *        deliver, and still reach the nearest ChargingStation with safety reserve.
     *
     * Returns std::nullopt if pickup or drop-off is unreachable from robot's position.
     */
    [[nodiscard]] std::optional<double> estimateRequiredBattery(
        const engine::SimulationEngine& engine,
        const agents::Robot& robot,
        const Order& order) const;

    /**
     * @brief Returns true if robot has enough battery to safely complete order.
     */
    [[nodiscard]] bool hasSufficientBatteryForOrder(
        const engine::SimulationEngine& engine,
        const agents::Robot& robot,
        const Order& order) const;

    /**
     * @brief Selects the nearest reachable and uncontested ChargingStation for robotId.
     */
    [[nodiscard]] std::optional<core::GridPosition> selectChargingStation(
        const engine::SimulationEngine& engine,
        core::RobotId robotId) const;

    /**
     * @brief Advances scheduling, simulation step, order lifecycle transitions,
     *        charging management, reassignment, and telemetry collection by one timestep.
     */
    engine::StepSummary step(engine::SimulationEngine& engine);

    /**
     * @brief Runs the scheduler + simulation loop until all submitted orders are Completed
     *        or maxSteps is reached.
     */
    void runUntilAllOrdersCompleted(
        engine::SimulationEngine& engine,
        std::size_t maxSteps);

    [[nodiscard]] const Order* findOrder(OrderId orderId) const noexcept;
    [[nodiscard]] const std::vector<Order>& orders() const noexcept { return orders_; }
    [[nodiscard]] std::optional<OrderId> activeOrderForRobot(core::RobotId robotId) const noexcept;
    [[nodiscard]] bool isRobotCharging(core::RobotId robotId) const noexcept;

    /**
     * @brief Computes live statistics strictly from actual simulated orders and robots.
     */
    [[nodiscard]] SchedulerStatistics statistics(
        const engine::SimulationEngine& engine) const;

private:
    Order* findOrderMutable(OrderId orderId) noexcept;
    void handleUnavailableRobots(engine::SimulationEngine& engine);
    void advancePickingToDelivering(engine::SimulationEngine& engine);
    void updateChargingRobots(engine::SimulationEngine& engine);
    void dispatchChargingForLowBatteryRobots(
        engine::SimulationEngine& engine,
        const std::unordered_set<core::RobotId>& forceChargeRobots);
    void assignQueuedOrders(
        engine::SimulationEngine& engine,
        std::unordered_set<core::RobotId>& insufficientBatteryRobotsOut);
    void processOrderArrivals(engine::SimulationEngine& engine);
    void recordUtilizationStep(const engine::SimulationEngine& engine);

    [[nodiscard]] std::optional<std::size_t> computeStaticPathDistance(
        const world::Warehouse& warehouse,
        const core::GridPosition& from,
        const core::GridPosition& to) const;

    SchedulerConfig config_{};
    navigation::AStarPathfinder spatialPathfinder_{};

    std::uint32_t nextOrderId_{1};
    std::vector<Order> orders_{};
    std::unordered_map<OrderId, std::size_t> orderIndexById_{};
    std::unordered_map<core::RobotId, OrderId> activeOrderByRobot_{};
    std::unordered_map<core::RobotId, core::GridPosition> chargingTargetByRobot_{};

    std::size_t ordersReassigned_{0};
    std::size_t chargingDispatches_{0};
    std::uint64_t totalRobotSteps_{0};
    std::uint64_t activeRobotSteps_{0};
};

} // namespace warehousemind::tasks
