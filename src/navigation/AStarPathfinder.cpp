#include "warehousemind/navigation/AStarPathfinder.hpp"

#include <algorithm>
#include <limits>
#include <queue>
#include <vector>

namespace warehousemind::navigation {

namespace {

struct OpenNode {
    int fScore{0};
    int hScore{0};
    core::GridPosition pos{};

    // Deterministic ordering for std::priority_queue (min-heap via greater comparison)
    bool operator>(const OpenNode& other) const noexcept {
        if (fScore != other.fScore) {
            return fScore > other.fScore;
        }
        if (hScore != other.hScore) {
            return hScore > other.hScore;
        }
        if (pos.y != other.pos.y) {
            return pos.y > other.pos.y;
        }
        return pos.x > other.pos.x;
    }
};

} // namespace

PathResult AStarPathfinder::findPath(
    const world::Warehouse& warehouse,
    const core::GridPosition& start,
    const core::GridPosition& goal,
    const PathQueryOptions& options) const {
    if (!warehouse.isInside(start) || !warehouse.isTraversable(start)) {
        return PathResult{PathStatus::InvalidStart, {}};
    }

    if (!warehouse.isInside(goal)) {
        return PathResult{PathStatus::InvalidGoal, {}};
    }

    if (!warehouse.isTraversable(goal)) {
        return PathResult{PathStatus::InaccessibleGoal, {}};
    }

    if (options.respectOccupancy) {
        const auto occupant = warehouse.occupantAt(goal);
        if (occupant.has_value() && occupant != options.ignoringRobot) {
            return PathResult{PathStatus::InaccessibleGoal, {}};
        }
    }

    if (start == goal) {
        return PathResult{PathStatus::Found, {}};
    }

    const int width = warehouse.width();
    const int height = warehouse.height();
    const std::size_t totalCells =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

    auto toIndex = [width](const core::GridPosition& p) noexcept -> std::size_t {
        return static_cast<std::size_t>(p.y) * static_cast<std::size_t>(width) +
               static_cast<std::size_t>(p.x);
    };

    constexpr int kUnreached = std::numeric_limits<int>::max();
    std::vector<int> gScore(totalCells, kUnreached);
    std::vector<std::size_t> cameFrom(totalCells, totalCells);
    std::vector<bool> closed(totalCells, false);

    const std::size_t startIdx = toIndex(start);
    const std::size_t goalIdx = toIndex(goal);
    gScore[startIdx] = 0;

    std::priority_queue<OpenNode, std::vector<OpenNode>, std::greater<OpenNode>> openSet;
    const int startH = start.manhattanDistance(goal);
    openSet.push(OpenNode{startH, startH, start});

    while (!openSet.empty()) {
        const OpenNode current = openSet.top();
        openSet.pop();

        const std::size_t currentIdx = toIndex(current.pos);
        if (closed[currentIdx]) {
            continue;
        }
        closed[currentIdx] = true;

        if (currentIdx == goalIdx) {
            std::vector<core::GridPosition> path;
            std::size_t traceIdx = goalIdx;
            while (traceIdx != startIdx) {
                const int x = static_cast<int>(traceIdx % static_cast<std::size_t>(width));
                const int y = static_cast<int>(traceIdx / static_cast<std::size_t>(width));
                path.push_back(core::GridPosition{x, y});
                traceIdx = cameFrom[traceIdx];
            }
            std::reverse(path.begin(), path.end());
            return PathResult{PathStatus::Found, std::move(path)};
        }

        const auto neighbors = warehouse.getTraversableNeighbors(
            current.pos,
            !options.respectOccupancy,
            options.ignoringRobot);

        for (const core::GridPosition& next : neighbors) {
            const std::size_t nextIdx = toIndex(next);
            if (closed[nextIdx]) {
                continue;
            }

            const int tentativeG = gScore[currentIdx] + 1;
            if (tentativeG < gScore[nextIdx]) {
                cameFrom[nextIdx] = currentIdx;
                gScore[nextIdx] = tentativeG;
                const int h = next.manhattanDistance(goal);
                openSet.push(OpenNode{tentativeG + h, h, next});
            }
        }
    }

    return PathResult{PathStatus::NoPathFound, {}};
}

} // namespace warehousemind::navigation
