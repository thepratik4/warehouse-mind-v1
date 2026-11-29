#pragma once

#include "warehousemind/core/Types.hpp"
#include "warehousemind/world/Warehouse.hpp"

#include <cstdint>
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
 * @brief Controls how dynamic robot occupancy is considered during path planning.
 */
struct PathQueryOptions {
    bool respectOccupancy{true};
    std::optional<core::RobotId> ignoringRobot{std::nullopt};
};

/**
 * @brief Result returned by an IPathfinder implementation.
 *
 * When status == PathStatus::Found, waypoints holds the ordered sequence of steps
 * from the first move after start up to and including goal. If start == goal,
 * waypoints is empty.
 */
struct PathResult {
    PathStatus status{PathStatus::NoPathFound};
    std::vector<core::GridPosition> waypoints{};

    [[nodiscard]] bool succeeded() const noexcept {
        return status == PathStatus::Found;
    }
};

/**
 * @brief Abstract pathfinding strategy interface (Dependency Inversion Principle).
 */
class IPathfinder {
public:
    virtual ~IPathfinder() = default;

    /**
     * @brief Computes a valid path from start to goal inside warehouse.
     */
    [[nodiscard]] virtual PathResult findPath(
        const world::Warehouse& warehouse,
        const core::GridPosition& start,
        const core::GridPosition& goal,
        const PathQueryOptions& options = {}) const = 0;
};

} // namespace warehousemind::navigation
