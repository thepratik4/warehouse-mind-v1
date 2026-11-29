#include "warehousemind/engine/ConsoleVisualizer.hpp"
#include "warehousemind/engine/SimulationEngine.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <vector>

namespace {

using namespace warehousemind::core;
using namespace warehousemind::engine;
using namespace warehousemind::world;

class RecordingObserver final : public ISimulationObserver {
public:
    void onStepCompleted(const StepSummary& summary) override {
        recorded.push_back(summary);
    }

    std::vector<StepSummary> recorded;
};

TEST(SimulationEngineTest, Navigates30x30ConfiguredWarehouseAndNotifiesObservers) {
    const std::filesystem::path mapPath =
        std::filesystem::path(WAREHOUSEMIND_SOURCE_DIR) / "config" / "warehouse_30x30.map";
    const auto cfg = WarehouseConfig::fromFile(mapPath);
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    auto observer = std::make_shared<RecordingObserver>();
    engine.addObserver(observer);

    const auto robotId = engine.spawnRobot({2, 2}, 1.0, 100.0);
    ASSERT_TRUE(robotId.has_value());

    const GridPosition destination{26, 27};
    const DispatchResult dispatch = engine.assignDestination(*robotId, destination);
    ASSERT_TRUE(dispatch.succeeded());
    EXPECT_GT(dispatch.routeLength, 0u);

    const auto summaries = engine.runUntilAllSettled(200);
    ASSERT_FALSE(summaries.empty());
    EXPECT_EQ(observer->recorded.size(), summaries.size());

    const auto* robot = engine.findRobot(*robotId);
    ASSERT_NE(robot, nullptr);
    EXPECT_EQ(robot->position(), destination);
    EXPECT_EQ(robot->status(), RobotStatus::Idle);
    EXPECT_LT(robot->batteryPercentage(), 100.0);
    EXPECT_EQ(robot->totalCellsTraveled(), dispatch.routeLength);
}

TEST(SimulationEngineTest, RejectsInvalidSpawnsAndInaccessibleDestinations) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#####",
        "#.#.#",
        "#.#.#",
        "#####"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};

    // Invalid spawns: out of bounds, wall, negative speed
    EXPECT_FALSE(engine.spawnRobot({-1, 1}).has_value());
    EXPECT_FALSE(engine.spawnRobot({0, 0}).has_value());
    EXPECT_FALSE(engine.spawnRobot({1, 1}, 0.0).has_value());

    const auto robotId = engine.spawnRobot({1, 1});
    ASSERT_TRUE(robotId.has_value());
    // Duplicate spawn on occupied cell fails
    EXPECT_FALSE(engine.spawnRobot({1, 1}).has_value());

    // Invalid / inaccessible destinations
    EXPECT_EQ(engine.assignDestination(RobotId{999}, {1, 2}).status, DispatchStatus::RobotNotFound);
    EXPECT_EQ(engine.assignDestination(*robotId, {10, 10}).status, DispatchStatus::InvalidDestination);
    EXPECT_EQ(engine.assignDestination(*robotId, {0, 0}).status, DispatchStatus::InaccessibleDestination);
    EXPECT_EQ(engine.assignDestination(*robotId, {3, 1}).status, DispatchStatus::NoPathFound);
}

TEST(SimulationEngineTest, ReplansAroundDynamicallyPlacedTemporaryObstacle) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#.....#",
        "#.....#",
        "#.....#",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto robotId = engine.spawnRobot({1, 1}, 1.0, 100.0);
    ASSERT_TRUE(robotId.has_value());

    const auto dispatch = engine.assignDestination(*robotId, {5, 1});
    ASSERT_TRUE(dispatch.succeeded());
    EXPECT_EQ(dispatch.routeLength, 4u);

    // Step once to (2, 1), then block (3, 1) dynamically
    engine.step();
    ASSERT_EQ(engine.findRobot(*robotId)->position(), (GridPosition{2, 1}));
    ASSERT_TRUE(engine.placeTemporaryObstacle({3, 1}));

    engine.runUntilAllSettled(20);
    const auto* robot = engine.findRobot(*robotId);
    ASSERT_NE(robot, nullptr);
    EXPECT_EQ(robot->position(), (GridPosition{5, 1}));
    EXPECT_EQ(robot->status(), RobotStatus::Idle);
}

TEST(SimulationEngineTest, RechargesRobotParkedAtChargingStation) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#####",
        "#C..#",
        "#####"
    });
    ASSERT_TRUE(cfg.has_value());

    BatteryModel battery;
    battery.chargeRatePerSecond = 10.0;
    SimulationEngine engine(Warehouse(*cfg), nullptr, SimulationConfig{1.0, true, true}, battery);

    const auto robotId = engine.spawnRobot({1, 1}, 1.0, 75.0);
    ASSERT_TRUE(robotId.has_value());

    const auto s1 = engine.step();
    ASSERT_EQ(s1.robots.size(), 1u);
    EXPECT_EQ(s1.robots[0].status, RobotStatus::Charging);
    EXPECT_DOUBLE_EQ(s1.robots[0].batteryPercentage, 85.0);

    engine.runUntilAllSettled(10);
    const auto* robot = engine.findRobot(*robotId);
    ASSERT_NE(robot, nullptr);
    EXPECT_DOUBLE_EQ(robot->batteryPercentage(), 100.0);
    EXPECT_EQ(robot->status(), RobotStatus::Idle);
}

TEST(SimulationEngineTest, HandlesMultiRobotOccupancyConflictWithoutCollision) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#.....#",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto r1 = engine.spawnRobot({1, 1}, 1.0, 100.0);
    const auto r2 = engine.spawnRobot({3, 1}, 1.0, 100.0);
    ASSERT_TRUE(r1.has_value());
    ASSERT_TRUE(r2.has_value());

    // Robot 2 stays idle at (3, 1); Robot 1 tries to go to (5, 1) through narrow corridor
    const auto d1 = engine.assignDestination(*r1, {5, 1});
    EXPECT_EQ(d1.status, DispatchStatus::NoPathFound);
    EXPECT_NE(engine.findRobot(*r1)->position(), engine.findRobot(*r2)->position());
}

TEST(ConsoleVisualizerTest, RendersRobotShelvesWallsFloorRouteAndGoal) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#..S..#",
        "#.....#",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto r1 = engine.spawnRobot({1, 1}, 1.0, 100.0);
    ASSERT_TRUE(r1.has_value());

    const auto dispatch = engine.assignDestination(*r1, {5, 1});
    ASSERT_TRUE(dispatch.succeeded());

    const auto* robot = engine.findRobot(*r1);
    ASSERT_NE(robot, nullptr);

    const std::string rendered = ConsoleVisualizer::render(engine.warehouse(), *robot);
    const std::string expected =
        "#######\n"
        "#R*S*G#\n"
        "#.***.#\n"
        "#######";
    EXPECT_EQ(rendered, expected);
}

} // namespace
