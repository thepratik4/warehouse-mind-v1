#include "warehousemind/navigation/AStarPathfinder.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <gtest/gtest.h>

namespace {

using namespace warehousemind::core;
using namespace warehousemind::navigation;
using namespace warehousemind::world;

TEST(AStarPathfinderTest, FindsShortestPathAroundShelvesAndObstacles) {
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

    // Every step must be adjacent (Manhattan distance 1) and traversable
    GridPosition prev = start;
    for (const auto& wp : result.waypoints) {
        EXPECT_EQ(prev.manhattanDistance(wp), 1);
        EXPECT_TRUE(warehouse.isTraversable(wp));
        prev = wp;
    }

    // Optimal detour down to y=4 and back up to y=1 takes (3 down + 4 right + 3 up) = 10 steps
    EXPECT_EQ(result.waypoints.size(), 10u);
}

TEST(AStarPathfinderTest, HandlesSameStartAndGoal) {
    Warehouse warehouse(5, 5, CellType::Empty);
    AStarPathfinder pathfinder;

    const PathResult result = pathfinder.findPath(warehouse, {2, 2}, {2, 2});
    EXPECT_TRUE(result.succeeded());
    EXPECT_TRUE(result.waypoints.empty());
}

TEST(AStarPathfinderTest, RejectsInvalidAndInaccessibleDestinations) {
    const auto cfg = WarehouseConfig::fromAsciiLines({
        "#####",
        "#.#.#",
        "#...#",
        "#####"
    });
    ASSERT_TRUE(cfg.has_value());
    Warehouse warehouse(*cfg);
    ASSERT_TRUE(warehouse.setCell({2, 2}, CellType::Wall));
    // Now (3, 1) is completely walled off from (1, 1)

    AStarPathfinder pathfinder;

    // Out-of-bounds start/goal
    EXPECT_EQ(pathfinder.findPath(warehouse, {-1, 1}, {1, 1}).status, PathStatus::InvalidStart);
    EXPECT_EQ(pathfinder.findPath(warehouse, {1, 1}, {10, 10}).status, PathStatus::InvalidGoal);

    // Goal is a wall
    EXPECT_EQ(pathfinder.findPath(warehouse, {1, 1}, {0, 0}).status, PathStatus::InaccessibleGoal);

    // Goal is traversable but enclosed by walls
    EXPECT_EQ(pathfinder.findPath(warehouse, {1, 1}, {3, 1}).status, PathStatus::NoPathFound);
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
    EXPECT_EQ(blocked.status, PathStatus::NoPathFound);

    const PathResult ignored = pathfinder.findPath(
        warehouse,
        {0, 1},
        {4, 1},
        PathQueryOptions{false, std::nullopt});
    EXPECT_EQ(ignored.status, PathStatus::Found);
}

} // namespace
