#pragma once

#include "warehousemind/agents/Robot.hpp"
#include "warehousemind/core/Types.hpp"
#include "warehousemind/world/Warehouse.hpp"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace warehousemind::engine {

/**
 * @brief Lightweight visualization input for rendering a robot, its route, and goal.
 */
struct RobotRenderInfo {
    core::GridPosition position{};
    std::optional<core::GridPosition> goal{};
    std::span<const core::GridPosition> route{};
};

/**
 * @brief Console ASCII visualizer for the warehouse floor, robots, routes, and goals.
 *
 * Legend:
 *   R = Robot
 *   S = Shelf
 *   # = Wall
 *   . = Empty floor
 *   * = Calculated route
 *   G = Goal
 */
class ConsoleVisualizer {
public:
    /**
     * @brief Renders the warehouse grid overlaid with a single robot, its route, and goal.
     */
    [[nodiscard]] static std::string render(
        const world::Warehouse& warehouse,
        const agents::Robot& robot);

    /**
     * @brief Renders the warehouse grid overlaid with one or more robots, routes, and goals.
     *
     * Overlay precedence (highest to lowest):
     *   1. Robot position ('R')
     *   2. Goal position ('G')
     *   3. Calculated route waypoints ('*')
     *   4. Base warehouse cell ('#', 'S', '.', etc.)
     */
    [[nodiscard]] static std::string render(
        const world::Warehouse& warehouse,
        std::span<const RobotRenderInfo> robots);
};

} // namespace warehousemind::engine
