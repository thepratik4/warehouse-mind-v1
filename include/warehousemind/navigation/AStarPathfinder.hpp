#pragma once

#include "warehousemind/navigation/IPathfinder.hpp"

namespace warehousemind::navigation {

/**
 * @brief Deterministic 4-connected A* pathfinder using Manhattan distance heuristic.
 *
 * Guarantees shortest grid path when one exists, handles invalid/out-of-bounds
 * positions and inaccessible destinations cleanly, and avoids non-traversable
 * cells (walls, shelves, temporary obstacles) as well as occupied cells when configured.
 */
class AStarPathfinder final : public IPathfinder {
public:
    [[nodiscard]] PathResult findPath(
        const world::Warehouse& warehouse,
        const core::GridPosition& start,
        const core::GridPosition& goal,
        const PathQueryOptions& options = {}) const override;
};

} // namespace warehousemind::navigation
