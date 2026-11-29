#include "warehousemind/agents/Robot.hpp"
#include "warehousemind/navigation/AStarPathfinder.hpp"
#include "warehousemind/world/Warehouse.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

namespace {

using namespace warehousemind::agents;
using namespace warehousemind::core;
using namespace warehousemind::navigation;
using namespace warehousemind::world;

TEST(RobotTest, ValidatesConstructionParameters) {
    EXPECT_THROW(Robot(kInvalidRobotId, {0, 0}), std::invalid_argument);
    EXPECT_THROW(Robot(RobotId{1}, {0, 0}, 0.0), std::invalid_argument);
    EXPECT_THROW(Robot(RobotId{1}, {0, 0}, -2.0), std::invalid_argument);
    EXPECT_THROW(Robot(RobotId{1}, {0, 0}, 1.0, -5.0), std::invalid_argument);
    EXPECT_THROW(Robot(RobotId{1}, {0, 0}, 1.0, 101.0), std::invalid_argument);

    Robot depleted(RobotId{1}, {1, 1}, 1.0, 0.0);
    EXPECT_EQ(depleted.status(), RobotStatus::OutOfBattery);
}

TEST(RobotTest, TracksSpeedAccumulatorAndRouteCompletion) {
    Robot robot(RobotId{7}, {0, 0}, /*movementSpeed=*/0.5, /*initialBattery=*/100.0);
    robot.assignRoute({2, 0}, {{1, 0}, {2, 0}});

    EXPECT_EQ(robot.status(), RobotStatus::Moving);
    EXPECT_EQ(robot.remainingWaypoints(), 2u);

    // At 0.5 cells/sec and dt=1.0s, it takes 2 ticks per cell
    robot.accumulateMovement(1.0);
    EXPECT_FALSE(robot.canMoveStep());

    robot.accumulateMovement(1.0);
    ASSERT_TRUE(robot.canMoveStep());
    robot.commitStep({1, 0}, 1.0);
    EXPECT_EQ(robot.position(), (GridPosition{1, 0}));
    EXPECT_DOUBLE_EQ(robot.batteryPercentage(), 99.0);
    EXPECT_EQ(robot.status(), RobotStatus::Moving);

    robot.accumulateMovement(1.0);
    EXPECT_FALSE(robot.canMoveStep());
    robot.accumulateMovement(1.0);
    ASSERT_TRUE(robot.canMoveStep());
    robot.commitStep({2, 0}, 1.0);

    EXPECT_EQ(robot.position(), (GridPosition{2, 0}));
    EXPECT_TRUE(robot.hasReachedDestination());
    EXPECT_EQ(robot.status(), RobotStatus::Idle);
    EXPECT_EQ(robot.totalCellsTraveled(), 2u);
}

TEST(RobotTest, TransitionsToOutOfBatteryAndRecharges) {
    Robot robot(RobotId{2}, {0, 0}, 1.0, 0.5);
    robot.assignRoute({1, 0}, {{1, 0}});
    robot.accumulateMovement(1.0);
    ASSERT_TRUE(robot.canMoveStep());
    robot.commitStep({1, 0}, 1.0);

    EXPECT_DOUBLE_EQ(robot.batteryPercentage(), 0.0);
    EXPECT_EQ(robot.status(), RobotStatus::OutOfBattery);

    robot.startCharging();
    robot.applyCharging(2.0, 10.0);
    EXPECT_DOUBLE_EQ(robot.batteryPercentage(), 20.0);
    EXPECT_EQ(robot.status(), RobotStatus::Charging);

    robot.applyCharging(10.0, 10.0);
    EXPECT_DOUBLE_EQ(robot.batteryPercentage(), 100.0);
    EXPECT_EQ(robot.status(), RobotStatus::Idle);
}

TEST(RobotTest, PlansPathAndStepsOneCellAtATimeWithWarehouse) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "######",
        "#..S.#",
        "#....#",
        "######"
    });
    ASSERT_TRUE(cfg.has_value());
    Warehouse warehouse(*cfg);
    AStarPathfinder pathfinder;

    Robot robot(RobotId{1}, {1, 1}, 1.0, 100.0);
    ASSERT_TRUE(warehouse.occupy({1, 1}, robot.id()));

    const PathResult plan = robot.planPath(warehouse, pathfinder, {4, 1});
    ASSERT_TRUE(plan.succeeded());
    ASSERT_EQ(plan.waypoints.size(), 5u);
    EXPECT_EQ(robot.status(), RobotStatus::Moving);

    std::size_t steps = 0;
    while (robot.stepAlongRoute(warehouse, 0.5)) {
        ++steps;
        EXPECT_EQ(warehouse.occupantAt(robot.position()), robot.id());
    }

    EXPECT_EQ(steps, 5u);
    EXPECT_EQ(robot.position(), (GridPosition{4, 1}));
    EXPECT_TRUE(robot.hasReachedDestination());
    EXPECT_EQ(robot.status(), RobotStatus::Idle);
    EXPECT_DOUBLE_EQ(robot.batteryPercentage(), 97.5);
}

} // namespace
