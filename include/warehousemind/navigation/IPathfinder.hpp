#pragma once

#include "warehousemind/core/Types.hpp"
#include "warehousemind/world/Warehouse.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace warehousemind::navigation {

/**
 * @brief Outcome classification of a pathfinding query.
 */
enum class PathStatus : std::uint8_t {
    Found = 0,
    InvalidStart,
    InvalidGoal,
    InaccessibleGoal,
    NoPathFound
};

[[nodiscard]] constexpr std::string_view toString(PathStatus status) noexcept {
    switch (status) {
        case PathStatus::Found:
            return "Found";
        case PathStatus::InvalidStart:
            return "InvalidStart";
        case PathStatus::InvalidGoal:
            return "InvalidGoal";
        case PathStatus::InaccessibleGoal:
            return "InaccessibleGoal";
        case PathStatus::NoPathFound:
            return "NoPathFound";
    }
    return "Unknown";
}

/**
 * @brief Neighborhood connectivity mode for grid pathfinding.
 *
 * Initial implementation uses FourWay cardinal movement; extendable to
 * EightWay diagonal movement in future pathfinding strategies.
 */
enum class MovementConnectivity : std::uint8_t {
    FourWay = 0
};

/**
 * @brief Configurable per-cell-type movement costs for traversable cells.
 *
 * All configured costs must be finite and strictly positive (> 0.0) to
 * preserve A* heuristic admissibility.
 */
struct MovementCostConfig {
    double emptyCellCost{1.0};
    double pickupStationCost{1.0};
    double dropOffStationCost{1.0};
    double chargingStationCost{1.0};

    [[nodiscard]] constexpr double costFor(core::CellType type) const noexcept {
        switch (type) {
            case core::CellType::Empty:
                return emptyCellCost;
            case core::CellType::PickupStation:
                return pickupStationCost;
            case core::CellType::DropOffStation:
                return dropOffStationCost;
            case core::CellType::ChargingStation:
                return chargingStationCost;
            case core::CellType::Shelf:
            case core::CellType::Wall:
            case core::CellType::TemporaryObstacle:
                return 0.0;
        }
        return 0.0;
    }

    [[nodiscard]] constexpr double minTraversableCost() const noexcept {
        return std::min({
            emptyCellCost,
            pickupStationCost,
            dropOffStationCost,
            chargingStationCost
        });
    }

    [[nodiscard]] bool isValid() const noexcept {
        auto validPositive = [](double v) noexcept {
            return std::isfinite(v) && v > 0.0;
        };
        return validPositive(emptyCellCost) &&
               validPositive(pickupStationCost) &&
               validPositive(dropOffStationCost) &&
               validPositive(chargingStationCost);
    }
};

/**
 * @brief Optional callback for custom per-step movement cost evaluation.
 *
 * Returning a positive finite cost overrides MovementCostConfig for the move
 * from `from` to `to`. Returning std::nullopt falls back to MovementCostConfig.
 */
using StepCostEvaluator = std::function<std::optional<double>(
    const world::Warehouse& warehouse,
    const core::GridPosition& from,
    const core::GridPosition& to)>;

/**
 * @brief Controls occupancy handling, connectivity, and movement costs during planning.
 */
struct PathQueryOptions {
    bool respectOccupancy{true};
    std::optional<core::RobotId> ignoringRobot{std::nullopt};
    MovementConnectivity connectivity{MovementConnectivity::FourWay};
    std::optional<MovementCostConfig> costConfig{std::nullopt};
    StepCostEvaluator customStepCost{};
    std::optional<double> minHeuristicStepCost{std::nullopt};
};

/**
 * @brief Result returned by an IPathfinder implementation.
 *
 * When status == PathStatus::Found, waypoints holds the ordered sequence of steps
 * from the first move after start up to and including goal. If start == goal,
 * waypoints is empty and totalCost is 0.0. When no valid path exists, status
 * indicates the failure reason and waypoints is empty.
 */
struct PathResult {
    PathStatus status{PathStatus::NoPathFound};
    std::vector<core::GridPosition> waypoints{};
    double totalCost{0.0};

    [[nodiscard]] bool succeeded() const noexcept {
        return status == PathStatus::Found;
    }

    [[nodiscard]] bool empty() const noexcept {
        return waypoints.empty();
    }
};

/**
 * @brief Abstract pathfinding strategy interface (Dependency Inversion Principle).
 */
class IPathfinder {
public:
    virtual ~IPathfinder() = default;

    /**
     * @brief Computes a valid minimum-cost path from start to goal inside warehouse.
     */
    [[nodiscard]] virtual PathResult findPath(
        const world::Warehouse& warehouse,
        const core::GridPosition& start,
        const core::GridPosition& goal,
        const PathQueryOptions& options = {}) const = 0;
};

} // namespace warehousemind::navigation
