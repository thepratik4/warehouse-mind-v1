#include "warehousemind/navigation/AStarPathfinder.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

namespace {

using namespace warehousemind::core;
using namespace warehousemind::navigation;
using namespace warehousemind::world;

TEST(AStarPathfinderTest, StraightLineMovementHorizontalAndVertical) {
    Warehouse warehouse(8, 8, CellType::Empty);
    AStarPathfinder pathfinder;

    // Straight horizontal path: (1, 2) -> (6, 2) = 5 steps
    const PathResult horizontal = pathfinder.findPath(warehouse, {1, 2}, {6, 2});
    ASSERT_TRUE(horizontal.succeeded());
    EXPECT_EQ(horizontal.waypoints.size(), 5u);
    EXPECT_DOUBLE_EQ(horizontal.totalCost, 5.0);
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(horizontal.waypoints[static_cast<std::size_t>(i)], (GridPosition{2 + i, 2}));
    }

    // Straight vertical path: (3, 6) -> (3, 1) = 5 steps
    const PathResult vertical = pathfinder.findPath(warehouse, {3, 6}, {3, 1});
    ASSERT_TRUE(vertical.succeeded());
    EXPECT_EQ(vertical.waypoints.size(), 5u);
    EXPECT_DOUBLE_EQ(vertical.totalCost, 5.0);
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(vertical.waypoints[static_cast<std::size_t>(i)], (GridPosition{3, 5 - i}));
    }
}

TEST(AStarPathfinderTest, ObstacleAvoidanceAroundWallsShelvesAndBlockedCells) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#..S..#",
        "#..S..#",
        "#..X..#",
        "#.....#",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());
    Warehouse warehouse(*cfg);

    AStarPathfinder pathfinder;
    const GridPosition start{1, 1};
    const GridPosition goal{5, 1};

    const PathResult result = pathfinder.findPath(warehouse, start, goal);
    ASSERT_TRUE(result.succeeded());
    EXPECT_EQ(result.status, PathStatus::Found);
    ASSERT_FALSE(result.waypoints.empty());
    EXPECT_EQ(result.waypoints.back(), goal);

    // Every step must be 4-connected (Manhattan distance 1) and traversable
    GridPosition prev = start;
    for (const auto& wp : result.waypoints) {
        EXPECT_EQ(prev.manhattanDistance(wp), 1);
        EXPECT_TRUE(warehouse.isTraversable(wp));
        prev = wp;
    }

    // Optimal detour down to y=4 and back up to y=1 takes (3 down + 4 right + 3 up) = 10 steps
    EXPECT_EQ(result.waypoints.size(), 10u);
    EXPECT_DOUBLE_EQ(result.totalCost, 10.0);
}

TEST(AStarPathfinderTest, MultiplePossiblePathsSelectsShortestValidPath) {
    // Open 5x5 floor: multiple symmetric shortest paths exist from (0,0) to (4,4)
    Warehouse warehouse(5, 5, CellType::Empty);
    AStarPathfinder pathfinder;

    const GridPosition start{0, 0};
    const GridPosition goal{4, 4};
    const PathResult result = pathfinder.findPath(warehouse, start, goal);

    ASSERT_TRUE(result.succeeded());
    EXPECT_EQ(result.waypoints.size(), 8u);
    EXPECT_DOUBLE_EQ(result.totalCost, 8.0);
    EXPECT_EQ(result.waypoints.back(), goal);

    GridPosition prev = start;
    for (const auto& wp : result.waypoints) {
        EXPECT_EQ(prev.manhattanDistance(wp), 1);
        prev = wp;
    }
}

TEST(AStarPathfinderTest, SupportsConfigurableMovementCostsAcrossMultiplePaths) {
    // Two paths from (1,2) to (5,2):
    // - Upper/direct corridor passes through 3 ChargingStation cells ('C')
    // - Lower corridor detours through Empty floor cells ('.')
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#######",
        "#.....#",
        "#.CCC.#",
        "#.....#",
        "#######"
    });
    ASSERT_TRUE(cfg.has_value());
    Warehouse warehouse(*cfg);

    MovementCostConfig costs;
    costs.emptyCellCost = 1.0;
    costs.chargingStationCost = 5.0;

    AStarPathfinder pathfinder(costs);
    const PathResult result = pathfinder.findPath(warehouse, {1, 2}, {5, 2});

    ASSERT_TRUE(result.succeeded());
    // Direct path across 3 'C' cells + 1 '.' goal = 3*5 + 1 = 16.0
    // Detour through y=1 or y=3 all '.' cells = 6 steps * 1.0 = 6.0
    EXPECT_EQ(result.waypoints.size(), 6u);
    EXPECT_DOUBLE_EQ(result.totalCost, 6.0);
    for (const auto& wp : result.waypoints) {
        EXPECT_NE(warehouse.getCell(wp), CellType::ChargingStation);
    }

    // Invalid movement cost configs are rejected
    MovementCostConfig invalidCosts;
    invalidCosts.emptyCellCost = 0.0;
    EXPECT_THROW(AStarPathfinder{invalidCosts}, std::invalid_argument);
}

TEST(AStarPathfinderTest, UnreachableDestinationReturnsEmptyResult) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#####",
        "#.#.#",
        "#S#.#",
        "#####"
    });
    ASSERT_TRUE(cfg.has_value());
    Warehouse warehouse(*cfg);

    AStarPathfinder pathfinder;
    const PathResult result = pathfinder.findPath(warehouse, {1, 1}, {3, 1});

    EXPECT_FALSE(result.succeeded());
    EXPECT_EQ(result.status, PathStatus::NoPathFound);
    EXPECT_TRUE(result.empty());
    EXPECT_TRUE(result.waypoints.empty());
    EXPECT_DOUBLE_EQ(result.totalCost, 0.0);
}

TEST(AStarPathfinderTest, StartEqualsDestinationReturnsZeroCostEmptyWaypoints) {
    Warehouse warehouse(5, 5, CellType::Empty);
    AStarPathfinder pathfinder;

    const PathResult result = pathfinder.findPath(warehouse, {2, 2}, {2, 2});
    EXPECT_TRUE(result.succeeded());
    EXPECT_EQ(result.status, PathStatus::Found);
    EXPECT_TRUE(result.empty());
    EXPECT_DOUBLE_EQ(result.totalCost, 0.0);
}

TEST(AStarPathfinderTest, InvalidCoordinatesAndInaccessibleCellsReturnEmptyResult) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#####",
        "#..S#",
        "#...#",
        "#####"
    });
    ASSERT_TRUE(cfg.has_value());
    Warehouse warehouse(*cfg);

    AStarPathfinder pathfinder;

    const PathResult badStart = pathfinder.findPath(warehouse, {-1, 1}, {1, 1});
    EXPECT_FALSE(badStart.succeeded());
    EXPECT_EQ(badStart.status, PathStatus::InvalidStart);
    EXPECT_TRUE(badStart.empty());

    const PathResult nonTraversableStart = pathfinder.findPath(warehouse, {0, 0}, {1, 1});
    EXPECT_FALSE(nonTraversableStart.succeeded());
    EXPECT_EQ(nonTraversableStart.status, PathStatus::InvalidStart);
    EXPECT_TRUE(nonTraversableStart.empty());

    const PathResult badGoal = pathfinder.findPath(warehouse, {1, 1}, {10, 10});
    EXPECT_FALSE(badGoal.succeeded());
    EXPECT_EQ(badGoal.status, PathStatus::InvalidGoal);
    EXPECT_TRUE(badGoal.empty());

    const PathResult wallGoal = pathfinder.findPath(warehouse, {1, 1}, {0, 0});
    EXPECT_FALSE(wallGoal.succeeded());
    EXPECT_EQ(wallGoal.status, PathStatus::InaccessibleGoal);
    EXPECT_TRUE(wallGoal.empty());

    const PathResult shelfGoal = pathfinder.findPath(warehouse, {1, 1}, {3, 1});
    EXPECT_FALSE(shelfGoal.succeeded());
    EXPECT_EQ(shelfGoal.status, PathStatus::InaccessibleGoal);
    EXPECT_TRUE(shelfGoal.empty());
}

TEST(AStarPathfinderTest, RespectsRobotOccupancyWhenEnabled) {
    Warehouse warehouse(5, 3, CellType::Empty);
    ASSERT_TRUE(warehouse.setCell({2, 0}, CellType::Wall));
    ASSERT_TRUE(warehouse.setCell({2, 2}, CellType::Wall));
    ASSERT_TRUE(warehouse.occupy({2, 1}, RobotId{9}));

    AStarPathfinder pathfinder;
    const PathResult blocked = pathfinder.findPath(
        warehouse,
        {0, 1},
        {4, 1},
        PathQueryOptions{true, RobotId{1}});
    EXPECT_FALSE(blocked.succeeded());
    EXPECT_EQ(blocked.status, PathStatus::NoPathFound);
    EXPECT_TRUE(blocked.empty());

    PathQueryOptions ignoreOccupancy;
    ignoreOccupancy.respectOccupancy = false;
    const PathResult ignored = pathfinder.findPath(warehouse, {0, 1}, {4, 1}, ignoreOccupancy);
    EXPECT_TRUE(ignored.succeeded());
    EXPECT_EQ(ignored.status, PathStatus::Found);
    EXPECT_EQ(ignored.waypoints.size(), 4u);
}

} // namespace
