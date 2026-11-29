#include "warehousemind/agents/Robot.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

namespace {

using namespace warehousemind::agents;
using namespace warehousemind::core;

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

} // namespace
