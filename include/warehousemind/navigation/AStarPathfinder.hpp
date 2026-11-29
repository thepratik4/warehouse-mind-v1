#pragma once

#include "warehousemind/navigation/IPathfinder.hpp"

namespace warehousemind::navigation {

/**
 * @brief Deterministic 4-connected A* pathfinder using Manhattan distance heuristic.
 *
 * Guarantees the shortest/minimum-cost valid grid path when one exists, handles
 * invalid/out-of-bounds positions and inaccessible destinations cleanly, supports
 * configurable movement costs, and respects walls, shelves, temporary obstacles,
 * and dynamic robot occupancy.
 */
class AStarPathfinder final : public IPathfinder {
public:
    /**
     * @brief Constructs an AStarPathfinder with default movement cost weights.
     * @throws std::invalid_argument if defaultCosts contains non-positive or non-finite values.
     */
    explicit AStarPathfinder(MovementCostConfig defaultCosts = {});

    [[nodiscard]] const MovementCostConfig& defaultCosts() const noexcept { return defaultCosts_; }

    /**
     * @brief Updates the default movement cost weights.
     * @throws std::invalid_argument if costs contains non-positive or non-finite values.
     */
    void setDefaultCosts(const MovementCostConfig& costs);

    [[nodiscard]] PathResult findPath(
        const world::Warehouse& warehouse,
        const core::GridPosition& start,
        const core::GridPosition& goal,
        const PathQueryOptions& options = {}) const override;

private:
    MovementCostConfig defaultCosts_{};
};

} // namespace warehousemind::navigation
