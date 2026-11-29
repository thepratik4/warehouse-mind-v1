#include "warehousemind/engine/ConsoleVisualizer.hpp"

#include <sstream>
#include <vector>

namespace warehousemind::engine {

std::string ConsoleVisualizer::render(
    const world::Warehouse& warehouse,
    const agents::Robot& robot) {
    const RobotRenderInfo info{
        robot.position(),
        robot.destination(),
        robot.currentRoute()
    };
    return render(warehouse, std::span<const RobotRenderInfo>(&info, 1));
}

std::string ConsoleVisualizer::render(
    const world::Warehouse& warehouse,
    std::span<const RobotRenderInfo> robots) {
    const int width = warehouse.width();
    const int height = warehouse.height();
    const std::size_t totalCells =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

    auto toIndex = [width](const core::GridPosition& p) noexcept -> std::size_t {
        return static_cast<std::size_t>(p.y) * static_cast<std::size_t>(width) +
               static_cast<std::size_t>(p.x);
    };

    std::vector<char> canvas(totalCells, '.');
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const core::GridPosition pos{x, y};
            const auto cell = warehouse.getCell(pos).value_or(core::CellType::Empty);
            canvas[toIndex(pos)] = core::cellTypeToChar(cell);
        }
    }

    // 1. Calculated route waypoints ('*')
    for (const auto& robot : robots) {
        for (const core::GridPosition& wp : robot.route) {
            if (warehouse.isInside(wp)) {
                canvas[toIndex(wp)] = '*';
            }
        }
    }

    // 2. Goal position ('G')
    for (const auto& robot : robots) {
        if (robot.goal.has_value() && warehouse.isInside(*robot.goal)) {
            canvas[toIndex(*robot.goal)] = 'G';
        }
    }

    // 3. Robot position ('R') takes highest visual precedence
    for (const auto& robot : robots) {
        if (warehouse.isInside(robot.position)) {
            canvas[toIndex(robot.position)] = 'R';
        }
    }

    std::ostringstream oss;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            oss << canvas[toIndex(core::GridPosition{x, y})];
        }
        if (y + 1 < height) {
            oss << '\n';
        }
    }
    return oss.str();
}

} // namespace warehousemind::engine
