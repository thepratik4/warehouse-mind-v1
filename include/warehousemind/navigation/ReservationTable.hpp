#pragma once

#include "warehousemind/core/Types.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>

namespace warehousemind::navigation {

/**
 * @brief Directed grid transition edge between adjacent cells during [t -> t+1].
 */
struct DirectedEdge {
    core::GridPosition from{};
    core::GridPosition to{};

    [[nodiscard]] constexpr bool operator==(const DirectedEdge&) const noexcept = default;
};

struct DirectedEdgeHash {
    std::size_t operator()(const DirectedEdge& edge) const noexcept {
        const std::size_t h1 = std::hash<core::GridPosition>{}(edge.from);
        const std::size_t h2 = std::hash<core::GridPosition>{}(edge.to);
        return h1 ^ (h2 + 0x9e3779b97f4a7c15ULL + (h1 << 6) + (h1 >> 2));
    }
};

/**
 * @brief Indefinite stationary reservation for a robot parked at a cell from fromTimestep onward.
 */
struct StationaryHold {
    core::RobotId robotId{};
    std::uint64_t fromTimestep{0};
};

/**
 * @brief Space-time reservation table coordinating multiple robots across (x, y, t).
 *
 * Tracks:
 *  - Vertex reservations at specific timesteps (preventing two robots occupying the same cell).
 *  - Directed edge reservations on [t -> t+1] (preventing head-on edge swapping).
 *  - Stationary holds from a timestep onward (protecting idle/waiting robots at rest).
 */
class ReservationTable {
public:
    /**
     * @brief Returns true if cell pos is unreserved at timestep (ignoring ignoringRobot).
     */
    [[nodiscard]] bool isVertexAvailable(
        const core::GridPosition& pos,
        std::uint64_t timestep,
        std::optional<core::RobotId> ignoringRobot = std::nullopt) const noexcept;

    /**
     * @brief Returns true if moving from -> to during [timestep -> timestep + 1]
     *        does not cause a head-on swap with another robot's reverse edge (to -> from).
     */
    [[nodiscard]] bool isEdgeAvailable(
        const core::GridPosition& from,
        const core::GridPosition& to,
        std::uint64_t timestep,
        std::optional<core::RobotId> ignoringRobot = std::nullopt) const noexcept;

    /**
     * @brief Returns true if no other robot has reserved pos at any timestep >= fromTimestep.
     */
    [[nodiscard]] bool isAvailableFrom(
        const core::GridPosition& pos,
        std::uint64_t fromTimestep,
        std::optional<core::RobotId> ignoringRobot = std::nullopt) const noexcept;

    /**
     * @brief Returns true if another robot holds an indefinite stationary hold at pos
     *        starting at or before upToTimestep.
     */
    [[nodiscard]] bool hasStationaryHold(
        const core::GridPosition& pos,
        std::uint64_t upToTimestep,
        std::optional<core::RobotId> ignoringRobot = std::nullopt) const noexcept;

    /**
     * @brief Reserves a single cell at a specific timestep.
     */
    bool reserveVertex(
        core::RobotId robotId,
        const core::GridPosition& pos,
        std::uint64_t timestep);

    /**
     * @brief Reserves a single directed move edge from -> to during [timestep -> timestep + 1].
     */
    bool reserveEdge(
        core::RobotId robotId,
        const core::GridPosition& from,
        const core::GridPosition& to,
        std::uint64_t timestep);

    /**
     * @brief Reserves an indefinite stationary hold at pos starting at fromTimestep.
     */
    void setStationaryHold(
        core::RobotId robotId,
        const core::GridPosition& pos,
        std::uint64_t fromTimestep);

    /**
     * @brief Atomically clears robotId's future reservations (>= startTimestep) and
     *        reserves its full trajectory starting from startPos at startTimestep.
     */
    bool reserveTrajectory(
        core::RobotId robotId,
        const core::GridPosition& startPos,
        std::uint64_t startTimestep,
        std::span<const core::GridPosition> waypoints,
        bool holdAtEnd = true);

    /**
     * @brief Removes all vertex, edge, and stationary reservations belonging to robotId.
     */
    void clearRobotReservations(core::RobotId robotId);

    /**
     * @brief Removes vertex/edge reservations for robotId at timesteps >= fromTimestep,
     *        plus any stationary hold belonging to robotId.
     */
    void clearRobotReservationsFrom(core::RobotId robotId, std::uint64_t fromTimestep);

    /**
     * @brief Prunes expired vertex and edge reservations strictly older than minTimestep.
     */
    void pruneBefore(std::uint64_t minTimestep);

    /**
     * @brief Clears all reservations across all timesteps.
     */
    void clear();

    [[nodiscard]] std::size_t reservedVertexCount() const noexcept;
    [[nodiscard]] std::size_t stationaryHoldCount() const noexcept { return stationaryHolds_.size(); }

private:
    std::unordered_map<std::uint64_t, std::unordered_map<core::GridPosition, core::RobotId>>
        vertexReservations_{};
    std::unordered_map<std::uint64_t, std::unordered_map<DirectedEdge, core::RobotId, DirectedEdgeHash>>
        edgeReservations_{};
    std::unordered_map<core::GridPosition, StationaryHold> stationaryHolds_{};
};

} // namespace warehousemind::navigation
