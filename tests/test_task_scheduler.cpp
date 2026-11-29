#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/SimulationEngine.hpp"
#include "warehousemind/tasks/Order.hpp"
#include "warehousemind/tasks/TaskScheduler.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <vector>

namespace {

using namespace warehousemind::core;
using namespace warehousemind::engine;
using namespace warehousemind::tasks;
using namespace warehousemind::world;

TEST(OrderLifecycleTest, EnforcesStrictStateMachineTransitions) {
    Order order(OrderId{1}, TaskUrgency::High, {2, 2}, {6, 4}, 0);
    EXPECT_EQ(order.status(), OrderStatus::Created);

    // Invalid out-of-order transitions are rejected
    EXPECT_FALSE(order.assignTo(RobotId{1}, 1));
    EXPECT_FALSE(order.startPicking(1));
    EXPECT_FALSE(order.startDelivering(1));
    EXPECT_FALSE(order.markCompleted(1));

    // Valid full lifecycle: Created -> Queued -> Assigned -> Picking -> Delivering -> Completed
    EXPECT_TRUE(order.markQueued());
    EXPECT_EQ(order.status(), OrderStatus::Queued);

    EXPECT_TRUE(order.assignTo(RobotId{3}, 2));
    EXPECT_EQ(order.status(), OrderStatus::Assigned);
    EXPECT_EQ(order.assignedRobot(), RobotId{3});

    EXPECT_TRUE(order.startPicking(5));
    EXPECT_EQ(order.status(), OrderStatus::Picking);

    EXPECT_TRUE(order.startDelivering(6));
    EXPECT_EQ(order.status(), OrderStatus::Delivering);

    EXPECT_TRUE(order.markCompleted(14));
    EXPECT_EQ(order.status(), OrderStatus::Completed);
    EXPECT_EQ(order.completionDurationSteps(), 14u);
}

TEST(TaskSchedulerTest, WalksOrderThroughCompleteLifecycleDuringSimulation) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "##########",
        "#C..P...D#",
        "#........#",
        "##########"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto r1 = engine.spawnRobot({1, 2}, 1.0, 100.0);
    ASSERT_TRUE(r1.has_value());

    TaskScheduler scheduler;
    const OrderId orderId = scheduler.createOrder({4, 1}, {8, 1}, TaskUrgency::Normal, 0);
    ASSERT_EQ(scheduler.findOrder(orderId)->status(), OrderStatus::Created);

    ASSERT_TRUE(scheduler.enqueueOrder(orderId));
    ASSERT_EQ(scheduler.findOrder(orderId)->status(), OrderStatus::Queued);

    bool sawAssigned = false;
    bool sawPicking = false;
    bool sawDelivering = false;
    bool sawCompleted = false;

    for (int i = 0; i < 25; ++i) {
        scheduler.step(engine);
        const OrderStatus st = scheduler.findOrder(orderId)->status();
        sawAssigned = sawAssigned || (st == OrderStatus::Assigned);
        sawPicking = sawPicking || (st == OrderStatus::Picking);
        sawDelivering = sawDelivering || (st == OrderStatus::Delivering);
        if (st == OrderStatus::Completed) {
            sawCompleted = true;
            break;
        }
    }

    EXPECT_TRUE(sawAssigned);
    EXPECT_TRUE(sawPicking);
    EXPECT_TRUE(sawDelivering);
    EXPECT_TRUE(sawCompleted);
    EXPECT_EQ(engine.findRobot(*r1)->position(), (GridPosition{8, 1}));
}

TEST(TaskSchedulerTest, SelectsNearestAvailableRobotAndRespectsPriority) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "###########",
        "#C........#",
        "#.........#",
        "###########"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto farRobot = engine.spawnRobot({1, 2}, 1.0, 100.0);
    const auto nearRobot = engine.spawnRobot({7, 2}, 1.0, 100.0);
    ASSERT_TRUE(farRobot.has_value());
    ASSERT_TRUE(nearRobot.has_value());

    TaskScheduler scheduler;
    const OrderId lowOrder = scheduler.submitOrder({2, 2}, {3, 2}, TaskUrgency::Low, 0);
    const OrderId criticalOrder = scheduler.submitOrder({8, 2}, {9, 2}, TaskUrgency::Critical, 0);

    scheduler.step(engine);

    // Critical order was matched first to its nearest robot (nearRobot at (7,2))
    EXPECT_EQ(scheduler.findOrder(criticalOrder)->assignedRobot(), nearRobot);
    EXPECT_EQ(scheduler.findOrder(lowOrder)->assignedRobot(), farRobot);
}

TEST(TaskSchedulerTest, RejectsInsufficientBatteryRobotAndSelectsNearestCharger) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "###########",
        "#C.......C#",
        "#..P...D..#",
        "###########"
    });
    ASSERT_TRUE(cfg.has_value());

    BatteryModel battery;
    battery.drainPerCell = 2.0; // Heavy drain: 8-cell trip + charger requires > 16%
    battery.chargeRatePerSecond = 25.0;

    SimulationEngine engine{
        Warehouse(*cfg),
        nullptr,
        SimulationConfig{},
        battery};

    // Robot 1 is closer to pickup (3,2) but has critically low battery (6%)
    const auto lowBatRobot = engine.spawnRobot({2, 2}, 1.0, 6.0);
    // Robot 2 is farther from pickup but has full battery (100%)
    const auto healthyRobot = engine.spawnRobot({8, 2}, 1.0, 100.0);
    ASSERT_TRUE(lowBatRobot.has_value());
    ASSERT_TRUE(healthyRobot.has_value());

    TaskScheduler scheduler;
    const OrderId orderId = scheduler.submitOrder({3, 2}, {7, 2}, TaskUrgency::High, 0);

    // Verify sufficiency guard rejects lowBatRobot
    const Order* orderPtr = scheduler.findOrder(orderId);
    ASSERT_NE(orderPtr, nullptr);
    EXPECT_FALSE(scheduler.hasSufficientBatteryForOrder(
        engine, *engine.findRobot(*lowBatRobot), *orderPtr));
    EXPECT_TRUE(scheduler.hasSufficientBatteryForOrder(
        engine, *engine.findRobot(*healthyRobot), *orderPtr));

    // Verify nearest charging station selection for lowBatRobot picks (1,1) over (9,1)
    const auto chosenCharger = scheduler.selectChargingStation(engine, *lowBatRobot);
    ASSERT_TRUE(chosenCharger.has_value());
    EXPECT_EQ(*chosenCharger, (GridPosition{1, 1}));

    scheduler.step(engine);

    // Order must go to healthyRobot, and lowBatRobot must be dispatched to charge
    EXPECT_EQ(scheduler.findOrder(orderId)->assignedRobot(), healthyRobot);
    EXPECT_TRUE(scheduler.isRobotCharging(*lowBatRobot));

    scheduler.runUntilAllOrdersCompleted(engine, 40);
    EXPECT_EQ(scheduler.findOrder(orderId)->status(), OrderStatus::Completed);
    EXPECT_GT(engine.findRobot(*lowBatRobot)->batteryPercentage(), 20.0);
}

TEST(TaskSchedulerTest, ReassignsOrderWhenAssignedRobotBecomesUnavailable) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#########",
        "#C......#",
        "#..P..D.#",
        "#########"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto r1 = engine.spawnRobot({2, 2}, 1.0, 100.0);
    const auto r2 = engine.spawnRobot({7, 1}, 1.0, 100.0);
    ASSERT_TRUE(r1.has_value());
    ASSERT_TRUE(r2.has_value());

    TaskScheduler scheduler;
    const OrderId orderId = scheduler.submitOrder({3, 2}, {6, 2}, TaskUrgency::High, 0);

    // Step 1: r1 is nearest to pickup (3,2) and receives the order
    scheduler.step(engine);
    ASSERT_EQ(scheduler.findOrder(orderId)->assignedRobot(), r1);

    // Mark r1 offline/unavailable mid-task
    ASSERT_TRUE(engine.setRobotAvailable(*r1, false));

    // Next steps should detect unavailability, requeue, reassign to r2, and complete
    scheduler.runUntilAllOrdersCompleted(engine, 40);

    const Order* completed = scheduler.findOrder(orderId);
    ASSERT_NE(completed, nullptr);
    EXPECT_EQ(completed->status(), OrderStatus::Completed);
    EXPECT_EQ(completed->assignedRobot(), r2);
    EXPECT_GE(completed->reassignmentCount(), 1u);

    const SchedulerStatistics stats = scheduler.statistics(engine);
    EXPECT_GE(stats.ordersReassigned, 1u);
    EXPECT_EQ(stats.ordersCompleted, 1u);
}

TEST(TaskSchedulerTest, HandlesContinuousOrderArrivalsAndComputesRealStatistics) {
    const std::filesystem::path mapPath =
        std::filesystem::path(WAREHOUSEMIND_SOURCE_DIR) / "config" / "warehouse_30x30.map";
    const auto cfg = WarehouseConfig::fromFile(mapPath);
    ASSERT_TRUE(cfg.has_value());

    Warehouse warehouse(*cfg);
    const auto pickups = warehouse.findCellsOfType(CellType::PickupStation);
    const auto dropOffs = warehouse.findCellsOfType(CellType::DropOffStation);
    const auto chargers = warehouse.findCellsOfType(CellType::ChargingStation);
    ASSERT_GE(pickups.size(), 6u);
    ASSERT_GE(dropOffs.size(), 4u);
    ASSERT_GE(chargers.size(), 4u);

    SimulationEngine engine{std::move(warehouse)};
    const std::vector<GridPosition> robotStarts{
        {3, 3}, {12, 3}, {22, 3}, {6, 16}, {18, 21}, {25, 26}
    };
    for (const GridPosition& pos : robotStarts) {
        ASSERT_TRUE(engine.spawnRobot(pos, 1.0, 100.0).has_value());
    }

    TaskScheduler scheduler;

    // Continuous order stream arriving at timesteps t = 0, 4, 8, 12, 16, 20, 24, 28
    std::size_t injectedCount = 0;
    constexpr std::size_t kTotalOrders = 8;
    for (std::size_t tick = 0; tick < 220; ++tick) {
        if (injectedCount < kTotalOrders && (tick % 4 == 0)) {
            const GridPosition pickup = pickups[(injectedCount * 3) % pickups.size()];
            const GridPosition dropOff = dropOffs[(injectedCount * 2) % dropOffs.size()];
            const TaskUrgency urgency = static_cast<TaskUrgency>(injectedCount % 4);
            const OrderId oid =
                scheduler.submitOrder(pickup, dropOff, urgency, engine.currentTimestep());
            ASSERT_TRUE(oid.isValid());
            ++injectedCount;
        }

        scheduler.step(engine);

        if (injectedCount == kTotalOrders &&
            scheduler.statistics(engine).ordersCompleted == kTotalOrders) {
            break;
        }
    }

    const SchedulerStatistics stats = scheduler.statistics(engine);
    EXPECT_EQ(stats.ordersCreated, kTotalOrders);
    EXPECT_EQ(stats.ordersCompleted, kTotalOrders);
    EXPECT_EQ(stats.unassignedOrders, 0u);
    EXPECT_GT(stats.averageCompletionTime, 0.0);
    EXPECT_GT(stats.robotUtilization, 0.0);
    EXPECT_LE(stats.robotUtilization, 1.0);
    EXPECT_GT(stats.averageDistanceTravelled, 0.0);
    EXPECT_EQ(engine.metrics().vertexCollisions, 0u);
    EXPECT_EQ(engine.metrics().edgeSwapCollisions, 0u);
}

} // namespace
