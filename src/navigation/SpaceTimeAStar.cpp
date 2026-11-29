#include "warehousemind/navigation/SpaceTimeAStar.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <unordered_map>
#include <vector>

namespace warehousemind::navigation {

namespace {

constexpr double kCostEpsilon = 1e-9;

struct SpaceTimeNode {
    double fScore{0.0};
    double hScore{0.0};
    std::uint64_t timestep{0};
    core::GridPosition pos{};
    std::size_t poolIndex{0};

    bool operator>(const SpaceTimeNode& other) const noexcept {
        if (std::abs(fScore - other.fScore) > kCostEpsilon) {
            return fScore > other.fScore;
        }
        if (std::abs(hScore - other.hScore) > kCostEpsilon) {
            return hScore > other.hScore;
        }
        if (timestep != other.timestep) {
            return timestep > other.timestep;
        }
        if (pos.y != other.pos.y) {
            return pos.y > other.pos.y;
        }
        return pos.x > other.pos.x;
    }
};

struct PoolEntry {
    core::GridPosition pos{};
    std::uint64_t timestep{0};
    double gScore{0.0};
    std::size_t parentIndex{std::numeric_limits<std::size_t>::max()};
    bool closed{false};
};

[[nodiscard]] std::uint64_t packStateKey(
    const core::GridPosition& pos,
    std::uint64_t relativeTime,
    int width) noexcept {
    const std::uint64_t cellIdx =
        static_cast<std::uint64_t>(pos.y) * static_cast<std::uint64_t>(width) +
        static_cast<std::uint64_t>(pos.x);
    return (relativeTime << 24) | (cellIdx & 0xFFFFFFULL);
}

} // namespace

PathResult SpaceTimeAStar::findPath(
    const world::Warehouse& warehouse,
    const ReservationTable& reservations,
    const core::GridPosition& start,
    const core::GridPosition& goal,
    const SpaceTimeQueryOptions& options) const {
    if (!warehouse.isInside(start) || !warehouse.isTraversable(start)) {
        return PathResult{PathStatus::InvalidStart, {}, 0.0};
    }

    if (!warehouse.isInside(goal)) {
        return PathResult{PathStatus::InvalidGoal, {}, 0.0};
    }

    if (!warehouse.isTraversable(goal)) {
        return PathResult{PathStatus::InaccessibleGoal, {}, 0.0};
    }

    if (!options.costConfig.isValid() ||
        !std::isfinite(options.waitStepCost) ||
        options.waitStepCost <= 0.0) {
        return PathResult{PathStatus::NoPathFound, {}, 0.0};
    }

    const auto& ignoreId = options.robotId;

    // Ensure start itself is not currently reserved by another robot
    if (!reservations.isVertexAvailable(start, options.startTimestep, ignoreId)) {
        return PathResult{PathStatus::InvalidStart, {}, 0.0};
    }

    if (start == goal) {
        if (!options.holdAtGoal ||
            reservations.isAvailableFrom(goal, options.startTimestep, ignoreId)) {
            return PathResult{PathStatus::Found, {}, 0.0};
        }
    }

    const int width = warehouse.width();
    const double minUnitCost = std::min(options.costConfig.minTraversableCost(), options.waitStepCost);
    const std::uint64_t maxRelTime = static_cast<std::uint64_t>(options.maxTimeHorizon);

    // O(1) prune: if another robot holds goal indefinitely within the horizon,
    // holding at goal is impossible without clearing/yielding that hold first.
    if (options.holdAtGoal &&
        reservations.hasStationaryHold(goal, options.startTimestep + maxRelTime, ignoreId)) {
        return PathResult{PathStatus::NoPathFound, {}, 0.0};
    }

    std::vector<PoolEntry> pool;
    pool.reserve(512);
    std::unordered_map<std::uint64_t, std::size_t> stateToPoolIndex;
    stateToPoolIndex.reserve(512);

    const std::uint64_t startKey = packStateKey(start, 0, width);
    pool.push_back(PoolEntry{start, options.startTimestep, 0.0, std::numeric_limits<std::size_t>::max(), false});
    stateToPoolIndex[startKey] = 0;

    std::priority_queue<SpaceTimeNode, std::vector<SpaceTimeNode>, std::greater<SpaceTimeNode>> openSet;
    const double startH = static_cast<double>(start.manhattanDistance(goal)) * minUnitCost;
    openSet.push(SpaceTimeNode{startH, startH, options.startTimestep, start, 0});

    while (!openSet.empty()) {
        const SpaceTimeNode current = openSet.top();
        openSet.pop();

        if (pool[current.poolIndex].closed) {
            continue;
        }
        pool[current.poolIndex].closed = true;

        if (current.pos == goal && current.timestep > options.startTimestep) {
            if (!options.holdAtGoal ||
                reservations.isAvailableFrom(goal, current.timestep, ignoreId)) {
                std::vector<core::GridPosition> path;
                std::size_t trace = current.poolIndex;
                while (trace != 0 && trace != std::numeric_limits<std::size_t>::max()) {
                    path.push_back(pool[trace].pos);
                    trace = pool[trace].parentIndex;
                }
                std::reverse(path.begin(), path.end());
                return PathResult{PathStatus::Found, std::move(path), pool[current.poolIndex].gScore};
            }
        }

        const std::uint64_t relTime = current.timestep - options.startTimestep;
        if (relTime >= maxRelTime) {
            continue;
        }

        const std::uint64_t nextTimestep = current.timestep + 1;
        const std::uint64_t nextRelTime = relTime + 1;

        // 4 cardinal moves + 1 explicit Wait-in-place transition
        std::vector<core::GridPosition> candidates = warehouse.getTraversableNeighbors(
            current.pos,
            /*ignoreOccupancy=*/true);
        candidates.push_back(current.pos);

        for (const core::GridPosition& nextPos : candidates) {
            if (!reservations.isVertexAvailable(nextPos, nextTimestep, ignoreId)) {
                continue;
            }
            if (!reservations.isEdgeAvailable(current.pos, nextPos, current.timestep, ignoreId)) {
                continue;
            }

            double stepCost = options.waitStepCost;
            if (nextPos != current.pos) {
                const auto cellOpt = warehouse.getCell(nextPos);
                if (!cellOpt.has_value()) {
                    continue;
                }
                stepCost = options.costConfig.costFor(*cellOpt);
                if (options.congestionPenalties != nullptr && options.congestionWeight > 0.0) {
                    const auto cIt = options.congestionPenalties->find(nextPos);
                    if (cIt != options.congestionPenalties->end() && cIt->second > 0.0) {
                        stepCost += cIt->second * options.congestionWeight;
                    }
                }
            }
            if (!std::isfinite(stepCost) || stepCost <= 0.0) {
                continue;
            }

            const double tentativeG = pool[current.poolIndex].gScore + stepCost;
            const std::uint64_t nextKey = packStateKey(nextPos, nextRelTime, width);
            const auto existingIt = stateToPoolIndex.find(nextKey);

            if (existingIt != stateToPoolIndex.end()) {
                PoolEntry& existing = pool[existingIt->second];
                if (existing.closed || tentativeG + kCostEpsilon >= existing.gScore) {
                    continue;
                }
                existing.gScore = tentativeG;
                existing.parentIndex = current.poolIndex;
                const double h = static_cast<double>(nextPos.manhattanDistance(goal)) * minUnitCost;
                openSet.push(SpaceTimeNode{tentativeG + h, h, nextTimestep, nextPos, existingIt->second});
            } else {
                const std::size_t newIdx = pool.size();
                pool.push_back(PoolEntry{nextPos, nextTimestep, tentativeG, current.poolIndex, false});
                stateToPoolIndex[nextKey] = newIdx;
                const double h = static_cast<double>(nextPos.manhattanDistance(goal)) * minUnitCost;
                openSet.push(SpaceTimeNode{tentativeG + h, h, nextTimestep, nextPos, newIdx});
            }
        }
    }

    return PathResult{PathStatus::NoPathFound, {}, 0.0};
}

} // namespace warehousemind::navigation
