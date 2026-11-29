#include "warehousemind/agents/Robot.hpp"
#include "warehousemind/core/Types.hpp"
#include "warehousemind/engine/SimulationEngine.hpp"
#include "warehousemind/navigation/ReservationTable.hpp"
#include "warehousemind/navigation/SpaceTimeAStar.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <vector>

namespace {

using namespace warehousemind::agents;
using namespace warehousemind::core;
using namespace warehousemind::engine;
using namespace warehousemind::navigation;
using namespace warehousemind::world;

TEST(ReservationTableTest, PreventsVertexConflictsAndEdgeSwapping) {
    ReservationTable table;
    const RobotId r1{1};
    const RobotId r2{2};

    const std::vector<GridPosition> r1Path{{2, 1}, {3, 1}};
    ASSERT_TRUE(table.reserveTrajectory(r1, {1, 1}, 0, r1Path, true));

    // Same cell at t=1 is blocked for r2
    EXPECT_FALSE(table.isVertexAvailable({2, 1}, 1, r2));
    // Reversed edge (2,1) -> (1,1) during [0 -> 1] is blocked (edge swap)
    EXPECT_FALSE(table.isEdgeAvailable({2, 1}, {1, 1}, 0, r2));
    // Stationary hold at (3,1) blocks t >= 2
    EXPECT_FALSE(table.isVertexAvailable({3, 1}, 5, r2));
    // Different cell or after r1 vacated (1,1) at t=1 is available
    EXPECT_TRUE(table.isVertexAvailable({1, 1}, 1, r2));
}

TEST(SpaceTimeAStarTest, InsertsWaitStepToAvoidCrossingConflict) {
    Warehouse warehouse(5, 5, CellType::Empty);
    ReservationTable table;

    // Robot 1 moves straight east across (2,2) at t=2
    ASSERT_TRUE(table.reserveTrajectory(
        RobotId{1},
        {0, 2},
        0,
        std::vector<GridPosition>{{1, 2}, {2, 2}, {3, 2}, {4, 2}},
        true));

    // Robot 2 moves north from (2,4) to (2,0) — direct path hits (2,2) at t=2
    SpaceTimeAStar planner;
    SpaceTimeQueryOptions opts;
    opts.startTimestep = 0;
    opts.robotId = RobotId{2};
    const PathResult r2Path = planner.findPath(warehouse, table, {2, 4}, {2, 0}, opts);

    ASSERT_TRUE(r2Path.succeeded());
    ASSERT_GE(r2Path.waypoints.size(), 4u);
    // At t=2 (index 1), Robot 2 must NOT be at (2, 2)
    EXPECT_NE(r2Path.waypoints[1], (GridPosition{2, 2}));
    EXPECT_EQ(r2Path.waypoints.back(), (GridPosition{2, 0}));
}

TEST(MultiAgentPriorityTest, OrdersByUrgencyWaitingDurationAndDistance) {
    Robot lowUrgent(RobotId{1}, {0, 0});
    lowUrgent.assignRoute({10, 0}, {{1, 0}});
    lowUrgent.setTaskUrgency(TaskUrgency::Low);

    Robot normalFar(RobotId{2}, {0, 0});
    normalFar.assignRoute({10, 0}, {{1, 0}});
    normalFar.setTaskUrgency(TaskUrgency::Normal);

    Robot normalNear(RobotId{3}, {0, 0});
    normalNear.assignRoute({2, 0}, {{1, 0}});
    normalNear.setTaskUrgency(TaskUrgency::Normal);

    Robot normalWaited(RobotId{4}, {0, 0});
    normalWaited.assignRoute({10, 0}, {{1, 0}});
    normalWaited.setTaskUrgency(TaskUrgency::Normal);
    normalWaited.markWaiting();
    normalWaited.markWaiting();

    Robot criticalRobot(RobotId{5}, {0, 0});
    criticalRobot.assignRoute({20, 0}, {{1, 0}});
    criticalRobot.setTaskUrgency(TaskUrgency::Critical);

    EXPECT_GT(normalFar.priorityScore(), lowUrgent.priorityScore());
    EXPECT_GT(normalNear.priorityScore(), normalFar.priorityScore());
    EXPECT_GT(normalWaited.priorityScore(), normalNear.priorityScore());
    EXPECT_GT(criticalRobot.priorityScore(), normalWaited.priorityScore());
}

TEST(MultiAgentCoordinationTest, TwoRobotsApproachingSameCellCoordinateWithoutCollision) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#.....#",
        "#.....#",
        "#.....#",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto r1 = engine.spawnRobot({1, 2});
    const auto r2 = engine.spawnRobot({5, 2});
    ASSERT_TRUE(r1.has_value());
    ASSERT_TRUE(r2.has_value());

    // Both converge toward (3, 2) and pass through to opposite sides
    const auto results = engine.dispatchTasks({
        {*r1, {4, 2}, TaskUrgency::High},
        {*r2, {2, 2}, TaskUrgency::Normal}
    });
    ASSERT_EQ(results.size(), 2u);
    EXPECT_TRUE(results[0].succeeded());
    EXPECT_TRUE(results[1].succeeded());

    engine.runUntilAllSettled(40);
    EXPECT_EQ(engine.findRobot(*r1)->position(), (GridPosition{4, 2}));
    EXPECT_EQ(engine.findRobot(*r2)->position(), (GridPosition{2, 2}));
    EXPECT_EQ(engine.metrics().vertexCollisions, 0u);
    EXPECT_EQ(engine.metrics().edgeSwapCollisions, 0u);
}

TEST(MultiAgentCoordinationTest, TwoRobotsCrossingPathsAvoidIntersectionCollision) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#.....#",
        "#.....#",
        "#.....#",
        "#.....#",
        "#.....#",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto r1 = engine.spawnRobot({1, 3});
    const auto r2 = engine.spawnRobot({3, 1});
    ASSERT_TRUE(r1.has_value());
    ASSERT_TRUE(r2.has_value());

    // Straight paths cross (3, 3) simultaneously at t=2
    const auto results = engine.dispatchTasks({
        {*r1, {5, 3}, TaskUrgency::High},
        {*r2, {3, 5}, TaskUrgency::Low}
    });
    ASSERT_TRUE(results[0].succeeded());
    ASSERT_TRUE(results[1].succeeded());

    engine.runUntilAllSettled(40);
    EXPECT_EQ(engine.findRobot(*r1)->position(), (GridPosition{5, 3}));
    EXPECT_EQ(engine.findRobot(*r2)->position(), (GridPosition{3, 5}));
    EXPECT_EQ(engine.metrics().vertexCollisions, 0u);
    EXPECT_EQ(engine.metrics().edgeSwapCollisions, 0u);
}

TEST(MultiAgentCoordinationTest, HeadOnCollisionPreventionInCorridorWithPassingBay) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#.....#",
        "###.###",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto r1 = engine.spawnRobot({1, 1});
    const auto r2 = engine.spawnRobot({5, 1});
    ASSERT_TRUE(r1.has_value());
    ASSERT_TRUE(r2.has_value());

    // Head-on swap in a 1-wide corridor with a single passing bay at (3, 2)
    const auto results = engine.dispatchTasks({
        {*r1, {5, 1}, TaskUrgency::High},
        {*r2, {1, 1}, TaskUrgency::Low}
    });
    ASSERT_TRUE(results[0].succeeded());
    ASSERT_TRUE(results[1].succeeded());

    engine.runUntilAllSettled(50);
    EXPECT_EQ(engine.findRobot(*r1)->position(), (GridPosition{5, 1}));
    EXPECT_EQ(engine.findRobot(*r2)->position(), (GridPosition{1, 1}));
    EXPECT_EQ(engine.metrics().vertexCollisions, 0u);
    EXPECT_EQ(engine.metrics().edgeSwapCollisions, 0u);
}

TEST(MultiAgentCoordinationTest, CongestionThroughSharedBottleneckDoorway) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#########",
        "#...#...#",
        "#.......#",
        "#...#...#",
        "#########"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    // 3 robots on left room -> right room; 3 robots on right room -> left room via single doorway (4,2)
    const std::vector<GridPosition> starts{{1, 1}, {1, 2}, {1, 3}, {7, 1}, {7, 2}, {7, 3}};
    const std::vector<GridPosition> goals{{7, 1}, {7, 2}, {7, 3}, {1, 1}, {1, 2}, {1, 3}};

    std::vector<TaskAssignment> tasks;
    for (std::size_t i = 0; i < starts.size(); ++i) {
        const auto id = engine.spawnRobot(starts[i]);
        ASSERT_TRUE(id.has_value());
        tasks.push_back(TaskAssignment{*id, goals[i], i < 3 ? TaskUrgency::High : TaskUrgency::Normal});
    }

    const auto results = engine.dispatchTasks(tasks);
    for (const auto& res : results) {
        ASSERT_TRUE(res.succeeded());
    }

    engine.runUntilAllSettled(120);
    for (std::size_t i = 0; i < tasks.size(); ++i) {
        EXPECT_EQ(engine.findRobot(tasks[i].robotId)->position(), goals[i]);
    }
    EXPECT_EQ(engine.metrics().vertexCollisions, 0u);
    EXPECT_EQ(engine.metrics().edgeSwapCollisions, 0u);
}

TEST(MultiAgentCoordinationTest, DeadlockDetectionAndPriorityYieldRecovery) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#.....#",
        "###.###",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());

    // Place Robot 1 at (1, 1) wanting (5, 1), while Robot 2 is parked Idle at (3, 1)
    // blocking the single-lane corridor. Deadlock detection detects the stalled wait-for
    // dependency, yields Robot 2 into the passing bay (3, 2), lets Robot 1 pass, and restores Robot 2.
    SimulationConfig simCfg;
    simCfg.deadlockWaitThreshold = 2;
    SimulationEngine engine{Warehouse(*cfg), nullptr, simCfg};

    const auto r1 = engine.spawnRobot({1, 1});
    const auto r2 = engine.spawnRobot({3, 1});
    ASSERT_TRUE(r1.has_value());
    ASSERT_TRUE(r2.has_value());

    // Force r1 into a blocked task targeting (5, 1) across r2 at (3, 1)
    const auto d1 = engine.assignDestination(*r1, {5, 1}, TaskUrgency::Critical);
    EXPECT_EQ(d1.status, DispatchStatus::NoPathFound);
    // Dispatch via batch with r2 staying at (3, 1):
    const auto batch = engine.dispatchTasks({
        {*r1, {5, 1}, TaskUrgency::Critical}
    });
    ASSERT_TRUE(batch[0].succeeded());

    engine.runUntilAllSettled(50);

    EXPECT_EQ(engine.findRobot(*r1)->position(), (GridPosition{5, 1}));
    EXPECT_EQ(engine.findRobot(*r2)->position(), (GridPosition{3, 1}));
    EXPECT_GE(engine.metrics().deadlocksDetected, 1u);
    EXPECT_GE(engine.metrics().deadlocksResolved, 1u);
    EXPECT_EQ(engine.metrics().vertexCollisions, 0u);
    EXPECT_EQ(engine.metrics().edgeSwapCollisions, 0u);
}

TEST(MultiAgentCoordinationTest, RecoversAfterDynamicallyBlockedRoutes) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#########",
        "#.......#",
        "#.......#",
        "#.......#",
        "#########"
    });
    ASSERT_TRUE(cfg.has_value());

    SimulationEngine engine{Warehouse(*cfg)};
    const auto r1 = engine.spawnRobot({1, 1});
    const auto r2 = engine.spawnRobot({1, 3});
    ASSERT_TRUE(r1.has_value());
    ASSERT_TRUE(r2.has_value());

    const auto results = engine.dispatchTasks({
        {*r1, {7, 1}, TaskUrgency::High},
        {*r2, {7, 3}, TaskUrgency::Normal}
    });
    ASSERT_TRUE(results[0].succeeded());
    ASSERT_TRUE(results[1].succeeded());

    // Step once, then block both initial straight corridors dynamically
    engine.step();
    ASSERT_TRUE(engine.placeTemporaryObstacle({4, 1}));
    ASSERT_TRUE(engine.placeTemporaryObstacle({4, 3}));

    engine.runUntilAllSettled(50);
    EXPECT_EQ(engine.findRobot(*r1)->position(), (GridPosition{7, 1}));
    EXPECT_EQ(engine.findRobot(*r2)->position(), (GridPosition{7, 3}));
    EXPECT_GE(engine.metrics().replanEvents, 2u);
    EXPECT_EQ(engine.metrics().vertexCollisions, 0u);
    EXPECT_EQ(engine.metrics().edgeSwapCollisions, 0u);
}

void runFleetBenchmarkAndVerify(std::size_t robotCount) {
    const std::filesystem::path mapPath =
        std::filesystem::path(WAREHOUSEMIND_SOURCE_DIR) / "config" / "warehouse_30x30.map";
    const auto cfg = WarehouseConfig::fromFile(mapPath);
    ASSERT_TRUE(cfg.has_value());

    Warehouse warehouse(*cfg);

    // Collect distinct traversable floor/station positions in deterministic scan order
    std::vector<GridPosition> validStarts;
    std::vector<GridPosition> validGoals;
    for (int y = 1; y < warehouse.height() - 1; ++y) {
        for (int x = 1; x < warehouse.width() - 1; ++x) {
            const GridPosition p{x, y};
            if (warehouse.isTraversable(p)) {
                validStarts.push_back(p);
            }
        }
    }
    ASSERT_GE(validStarts.size(), robotCount * 2);

    // Spread starts from top/left corridors and goals across opposite side of warehouse
    validGoals = validStarts;
    std::reverse(validGoals.begin(), validGoals.end());

    SimulationEngine engine{std::move(warehouse)};
    std::vector<TaskAssignment> tasks;
    tasks.reserve(robotCount);

    std::size_t startCursor = 0;
    std::size_t goalCursor = 0;
    for (std::size_t i = 0; i < robotCount; ++i) {
        const GridPosition start = validStarts[startCursor];
        startCursor += 7; // spread robots across corridors
        const GridPosition goal = validGoals[goalCursor];
        goalCursor += 9;

        const auto id = engine.spawnRobot(start, 1.0, 100.0);
        ASSERT_TRUE(id.has_value());
        const TaskUrgency urgency = static_cast<TaskUrgency>(i % 4);
        tasks.push_back(TaskAssignment{*id, goal, urgency});
    }

    const auto results = engine.dispatchTasks(tasks);
    ASSERT_EQ(results.size(), robotCount);
    for (const auto& res : results) {
        ASSERT_TRUE(res.succeeded());
    }

    engine.runUntilAllSettled(300);

    for (const auto& task : tasks) {
        const auto* robot = engine.findRobot(task.robotId);
        ASSERT_NE(robot, nullptr);
        EXPECT_EQ(robot->position(), task.destination);
        EXPECT_EQ(robot->status(), RobotStatus::Idle);
    }

    EXPECT_EQ(engine.metrics().vertexCollisions, 0u);
    EXPECT_EQ(engine.metrics().edgeSwapCollisions, 0u);
    EXPECT_GT(engine.metrics().totalSteps, 0u);
}

TEST(MultiAgentScaleTest, Coordinates5RobotsWithZeroCollisions) {
    runFleetBenchmarkAndVerify(5);
}

TEST(MultiAgentScaleTest, Coordinates10RobotsWithZeroCollisions) {
    runFleetBenchmarkAndVerify(10);
}

TEST(MultiAgentScaleTest, Coordinates20RobotsWithZeroCollisions) {
    runFleetBenchmarkAndVerify(20);
}

} // namespace
