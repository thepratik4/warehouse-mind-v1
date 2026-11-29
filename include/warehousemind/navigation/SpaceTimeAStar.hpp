#pragma once

#include "warehousemind/core/Types.hpp"
#include "warehousemind/navigation/IPathfinder.hpp"
#include "warehousemind/navigation/ReservationTable.hpp"
#include "warehousemind/world/Warehouse.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>

namespace warehousemind::navigation {

/**
 * @brief Parameters controlling Space-Time A* multi-agent route planning.
 */
struct SpaceTimeQueryOptions {
    std::uint64_t startTimestep{0};
    std::optional<core::RobotId> robotId{std::nullopt};
    MovementCostConfig costConfig{};
    double waitStepCost{1.0};
    std::size_t maxTimeHorizon{256};
    bool holdAtGoal{true};
    const std::unordered_map<core::GridPosition, double>* congestionPenalties{nullptr};
    double congestionWeight{0.0};
};

/**
 * @brief Space-time A* pathfinder operating over (x, y, t) states.
 *
 * Coordinates multiple robots in both space and time against a ReservationTable:
 *   - Supports 4-directional moves plus explicit Wait-in-place actions.
 *   - Prevents vertex collisions at (x, y, t+1).
 *   - Prevents head-on edge swapping on (u -> v) vs (v -> u) at [t -> t+1].
 *   - Respects static walls, shelves, and temporary obstacles in Warehouse.
 */
class SpaceTimeAStar {
public:
    /**
     * @brief Plans a collision-free space-time trajectory from start at startTimestep to goal.
     *
     * Returned waypoints[i] represents the robot's target position at startTimestep + 1 + i.
     * Repeated coordinates in waypoints indicate waiting in place for one timestep.
     */
    [[nodiscard]] PathResult findPath(
        const world::Warehouse& warehouse,
        const ReservationTable& reservations,
        const core::GridPosition& start,
        const core::GridPosition& goal,
        const SpaceTimeQueryOptions& options = {}) const;
};

} // namespace warehousemind::navigation
