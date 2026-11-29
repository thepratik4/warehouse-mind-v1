#include "warehousemind/navigation/AStarPathfinder.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <stdexcept>
#include <vector>

namespace warehousemind::navigation {

namespace {

constexpr double kCostEpsilon = 1e-9;

struct OpenNode {
    double fScore{0.0};
    double hScore{0.0};
    core::GridPosition pos{};

    // Deterministic ordering for std::priority_queue (min-heap via greater comparison)
    bool operator>(const OpenNode& other) const noexcept {
        if (std::abs(fScore - other.fScore) > kCostEpsilon) {
            return fScore > other.fScore;
        }
        if (std::abs(hScore - other.hScore) > kCostEpsilon) {
            return hScore > other.hScore;
        }
        if (pos.y != other.pos.y) {
            return pos.y > other.pos.y;
        }
        return pos.x > other.pos.x;
    }
};

} // namespace

AStarPathfinder::AStarPathfinder(MovementCostConfig defaultCosts)
    : defaultCosts_(defaultCosts) {
    if (!defaultCosts_.isValid()) {
        throw std::invalid_argument("AStarPathfinder movement costs must be finite and > 0.");
    }
}

void AStarPathfinder::setDefaultCosts(const MovementCostConfig& costs) {
    if (!costs.isValid()) {
        throw std::invalid_argument("AStarPathfinder movement costs must be finite and > 0.");
    }
    defaultCosts_ = costs;
}

PathResult AStarPathfinder::findPath(
    const world::Warehouse& warehouse,
    const core::GridPosition& start,
    const core::GridPosition& goal,
    const PathQueryOptions& options) const {
    if (!warehouse.isInside(start) || !warehouse.isTraversable(start)) {
        return PathResult{PathStatus::InvalidStart, {}, 0.0};
    }

    if (!warehouse.isInside(goal)) {
        return PathResult{PathStatus::InvalidGoal, {}, 0.0};
    }

    if (!warehouse.isTraversable(goal)) {
        return PathResult{PathStatus::InaccessibleGoal, {}, 0.0};
    }

    if (options.respectOccupancy) {
        const auto occupant = warehouse.occupantAt(goal);
        if (occupant.has_value() && occupant != options.ignoringRobot) {
            return PathResult{PathStatus::InaccessibleGoal, {}, 0.0};
        }
    }

    const MovementCostConfig activeCosts = options.costConfig.value_or(defaultCosts_);
    if (!activeCosts.isValid()) {
        return PathResult{PathStatus::NoPathFound, {}, 0.0};
    }

    if (start == goal) {
        return PathResult{PathStatus::Found, {}, 0.0};
    }

    double minUnitCost = options.minHeuristicStepCost.value_or(activeCosts.minTraversableCost());
    if (!std::isfinite(minUnitCost) || minUnitCost <= 0.0) {
        minUnitCost = activeCosts.minTraversableCost();
    }

    const int width = warehouse.width();
    const int height = warehouse.height();
    const std::size_t totalCells =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

    auto toIndex = [width](const core::GridPosition& p) noexcept -> std::size_t {
        return static_cast<std::size_t>(p.y) * static_cast<std::size_t>(width) +
               static_cast<std::size_t>(p.x);
    };

    constexpr double kUnreached = std::numeric_limits<double>::infinity();
    std::vector<double> gScore(totalCells, kUnreached);
    std::vector<std::size_t> cameFrom(totalCells, totalCells);
    std::vector<bool> closed(totalCells, false);

    const std::size_t startIdx = toIndex(start);
    const std::size_t goalIdx = toIndex(goal);
    gScore[startIdx] = 0.0;

    std::priority_queue<OpenNode, std::vector<OpenNode>, std::greater<OpenNode>> openSet;
    const double startH = static_cast<double>(start.manhattanDistance(goal)) * minUnitCost;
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
            return PathResult{PathStatus::Found, std::move(path), gScore[goalIdx]};
        }

        // Four-directional neighbors respecting walls, shelves, temporary obstacles, and occupancy
        const auto neighbors = warehouse.getTraversableNeighbors(
            current.pos,
            !options.respectOccupancy,
            options.ignoringRobot);

        for (const core::GridPosition& next : neighbors) {
            const std::size_t nextIdx = toIndex(next);
            if (closed[nextIdx]) {
                continue;
            }

            double stepCost = 0.0;
            if (options.customStepCost) {
                const auto customOpt = options.customStepCost(warehouse, current.pos, next);
                if (customOpt.has_value()) {
                    stepCost = *customOpt;
                } else {
                    const auto nextCell = warehouse.getCell(next);
                    stepCost = nextCell.has_value() ? activeCosts.costFor(*nextCell) : 0.0;
                }
            } else {
                const auto nextCell = warehouse.getCell(next);
                stepCost = nextCell.has_value() ? activeCosts.costFor(*nextCell) : 0.0;
            }

            if (!std::isfinite(stepCost) || stepCost <= 0.0) {
                continue;
            }

            const double tentativeG = gScore[currentIdx] + stepCost;
            if (tentativeG + kCostEpsilon < gScore[nextIdx]) {
                cameFrom[nextIdx] = currentIdx;
                gScore[nextIdx] = tentativeG;
                const double h = static_cast<double>(next.manhattanDistance(goal)) * minUnitCost;
                openSet.push(OpenNode{tentativeG + h, h, next});
            }
        }
    }

    return PathResult{PathStatus::NoPathFound, {}, 0.0};
}

} // namespace warehousemind::navigation
