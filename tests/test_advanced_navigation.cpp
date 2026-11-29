#include "warehousemind/core/SimulationEvent.hpp"
#include "warehousemind/engine/SimulationController.hpp"
#include "warehousemind/engine/SimulationEngine.hpp"
#include "warehousemind/navigation/SpaceTimeAStar.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <unordered_map>

namespace {

using namespace warehousemind::core;
using namespace warehousemind::engine;
using namespace warehousemind::navigation;
using namespace warehousemind::tasks;
using namespace warehousemind::world;

TEST(AdvancedNavigationTest, DetectsUpcomingObstacleAheadAndRecalculatesRoute) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#########",
        "#.......#",
        "#.......#",
        "#########"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationConfig simCfg;
    simCfg.obstacleLookaheadSteps = 3;
    SimulationEngine engine{Warehouse(*cfg), nullptr, simCfg};

    const auto r1 = engine.spawnRobot({1, 1}, 1.0, 100.0);
    ASSERT_TRUE(r1.has_value());
    ASSERT_TRUE(engine.assignDestination(*r1, {7, 1}).succeeded());

    // Place obstacle 2 steps ahead of r1 at (3, 1); lookahead should detect it and replan
    ASSERT_TRUE(engine.placeTemporaryObstacle({3, 1}));
    engine.step();

    EXPECT_GE(engine.metrics().obstacleDetections, 1u);
    EXPECT_GE(engine.metrics().replanEvents, 1u);

    engine.runUntilAllSettled(20);
    EXPECT_EQ(engine.findRobot(*r1)->position(), (GridPosition{7, 1}));
}

TEST(AdvancedNavigationTest, CongestionAwarePathfindingAvoidsHighTrafficCorridor) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#.....#",
        "#.#.#.#",
        "#.....#",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());

    Warehouse warehouse(*cfg);
    ReservationTable reservations;
    SpaceTimeAStar planner;

    // Simulate heavy traffic along the upper corridor y=1
    std::unordered_map<GridPosition, double> traffic;
    traffic[{2, 1}] = 6.0;
    traffic[{3, 1}] = 6.0;
    traffic[{4, 1}] = 6.0;

    SpaceTimeQueryOptions opts;
    opts.robotId = RobotId{1};
    opts.congestionPenalties = &traffic;
    opts.congestionWeight = 1.0;

    const PathResult route = planner.findPath(warehouse, reservations, {1, 2}, {5, 2}, opts);
    ASSERT_TRUE(route.succeeded());

    // Route should choose the lower uncongested corridor (y=3) instead of y=1
    bool usedLowerCorridor = false;
    for (const auto& wp : route.waypoints) {
        EXPECT_NE(wp.y, 1);
        if (wp.y == 3) {
            usedLowerCorridor = true;
        }
    }
    EXPECT_TRUE(usedLowerCorridor);
}

TEST(AdvancedNavigationTest, RecordsCongestionHotspotsAndPriorityIntersectionArbitration) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "###.###",
        "###.###",
        "#.....#",
        "###.###",
        "###.###",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationConfig simCfg;
    simCfg.congestionAlertThreshold = 2.0;
    simCfg.enableIntersectionPriority = true;

    SimulationEngine engine{Warehouse(*cfg), nullptr, simCfg};
    EXPECT_TRUE(engine.warehouse().isIntersection({3, 3}));

    const auto highRobot = engine.spawnRobot({2, 3}, 1.0, 100.0);
    const auto lowRobot = engine.spawnRobot({3, 2}, 1.0, 100.0);
    ASSERT_TRUE(highRobot.has_value());
    ASSERT_TRUE(lowRobot.has_value());

    // Both robots want the intersection cell (3, 3) on tick 1
    engine.setRobotUrgency(*highRobot, TaskUrgency::Critical);
    engine.setRobotUrgency(*lowRobot, TaskUrgency::Low);
    const auto d1 = engine.assignDestination(*highRobot, {5, 3}, TaskUrgency::Critical);
    EXPECT_TRUE(d1.succeeded());
    // Dispatch lowRobot to cross (3, 3) into (3, 5)
    const auto d2 = engine.assignDestination(*lowRobot, {3, 5}, TaskUrgency::Low);
    EXPECT_TRUE(d2.succeeded());

    engine.runUntilAllSettled(20);
    EXPECT_EQ(engine.findRobot(*highRobot)->position(), (GridPosition{5, 3}));
    EXPECT_EQ(engine.findRobot(*lowRobot)->position(), (GridPosition{3, 5}));
    EXPECT_EQ(engine.metrics().totalCollisions(), 0u);
    EXPECT_GT(engine.eventLog().size(), 0u);
}

TEST(AdvancedNavigationTest, ReroutesWhenTargetedChargingStationBecomesBlocked) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#########",
        "#C.....C#",
        "#.......#",
        "#########"
    });
    ASSERT_TRUE(cfg.has_value());

    BatteryModel bat;
    bat.chargeRatePerSecond = 20.0;
    auto controller = SimulationController::fromAsciiLines(
        {
            "#########",
            "#C.....C#",
            "#.......#",
            "#########"
        },
        SimulationConfig{},
        bat);

    // Spawn low-battery robot near left charger (1, 1) -> scheduler sends it to (1, 1)
    const auto r1 = controller->spawnRobot({3, 2}, 1.0, 15.0);
    ASSERT_TRUE(r1.isValid());
    controller->step();

    // Now block the left charging station (1, 1); scheduler should reroute to (7, 1)
    const auto blockedPos = controller->blockChargingStation(GridPosition{1, 1});
    ASSERT_TRUE(blockedPos.has_value());

    controller->stepN(20);
    const auto robots = controller->getRobotStates();
    ASSERT_EQ(robots.size(), 1u);
    EXPECT_GT(robots[0].batteryPercentage, 50.0);

    bool sawBlockedEvent = false;
    for (const auto& ev : controller->getEvents(50)) {
        if (ev.type == SimulationEventType::ChargingStationBlocked) {
            sawBlockedEvent = true;
            break;
        }
    }
    EXPECT_TRUE(sawBlockedEvent);
    EXPECT_GT(controller->unblockChargingStations(), 0u);
}

TEST(AdvancedNavigationTest, SupportsScenariosAisleDisableFleetResizeSpeedAndArrivalRate) {
    const std::filesystem::path mapPath =
        std::filesystem::path(WAREHOUSEMIND_SOURCE_DIR) / "config" / "warehouse_30x30.map";

    SimulationController controller;
    controller.loadScenario("bottleneck_crossroads", mapPath);
    EXPECT_EQ(controller.getRobotStates().size(), 8u);

    // Resize fleet, change robot speed, increase arrival rate, disable aisle, spawn emergency order
    EXPECT_EQ(controller.setFleetSize(10), 10u);
    controller.setAllRobotsSpeed(1.0);
    controller.setOrderArrivalRate(0.5);
    EXPECT_GT(controller.disableAisleRow(6), 0u);
    const auto emergencyId = controller.spawnEmergencyOrder(77);
    EXPECT_TRUE(emergencyId.isValid());

    controller.stepN(15);
    const auto snap = controller.getFullSnapshot();
    EXPECT_EQ(snap.timestep, 15u);
    EXPECT_EQ(snap.metrics.simulation.totalCollisions(), 0u);
    EXPECT_GT(snap.orders.size(), 6u);
    EXPECT_FALSE(snap.recentEvents.empty());

    EXPECT_GT(controller.enableAisleRow(6), 0u);

    controller.loadScenario("charging_stress", mapPath);
    controller.stepN(15);
    EXPECT_EQ(controller.getMetrics().simulation.totalCollisions(), 0u);

    controller.loadScenario("high_density_20", mapPath);
    EXPECT_EQ(controller.getRobotStates().size(), 20u);
    controller.stepN(10);
    EXPECT_EQ(controller.getMetrics().simulation.totalCollisions(), 0u);
}

} // namespace
