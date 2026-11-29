#pragma once

#include "warehousemind/core/Types.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace warehousemind::world {

/**
 * @brief Authoritative owner of the 2D warehouse floor layout and robot occupancy.
 *
 * Separates static/configured base cells from dynamic temporary obstacles so that
 * removing a temporary obstacle cleanly restores the underlying floor or station cell.
 * Maintains a 1:1 occupancy grid ensuring at most one robot occupies any cell.
 */
class Warehouse {
public:
    /**
     * @brief Constructs a warehouse from a validated configuration.
     * @throws std::invalid_argument if config.isValid() is false.
     */
    explicit Warehouse(const WarehouseConfig& config);

    /**
     * @brief Convenience constructor for a uniform grid of the specified dimensions.
     * @throws std::invalid_argument if width <= 0 or height <= 0.
     */
    Warehouse(int width, int height, core::CellType defaultCell = core::CellType::Empty);

    [[nodiscard]] core::GridDimensions dimensions() const noexcept { return dimensions_; }
    [[nodiscard]] int width() const noexcept { return dimensions_.width; }
    [[nodiscard]] int height() const noexcept { return dimensions_.height; }

    /**
     * @brief Returns true if pos lies within [0, width) x [0, height).
     */
    [[nodiscard]] bool isInside(const core::GridPosition& pos) const noexcept;

    /**
     * @brief Returns the effective CellType at pos (TemporaryObstacle overrides base cell).
     * @return std::nullopt if pos is out of bounds.
     */
    [[nodiscard]] std::optional<core::CellType> getCell(const core::GridPosition& pos) const noexcept;

    /**
     * @brief Sets the base cell type at pos.
     *
     * Refuses to place a non-traversable cell onto an already occupied coordinate
     * and refuses out-of-bounds coordinates. Setting TemporaryObstacle via setCell
     * activates the temporary obstacle overlay while keeping Empty underneath.
     */
    bool setCell(const core::GridPosition& pos, core::CellType type) noexcept;

    /**
     * @brief Places a dynamic TemporaryObstacle on a traversable, unoccupied cell.
     * @return false if out of bounds, already non-traversable, or currently occupied.
     */
    bool placeTemporaryObstacle(const core::GridPosition& pos) noexcept;

    /**
     * @brief Clears a dynamic TemporaryObstacle and restores the underlying base cell.
     * @return false if out of bounds or no temporary obstacle is present at pos.
     */
    bool removeTemporaryObstacle(const core::GridPosition& pos) noexcept;

    /**
     * @brief Returns true if pos is in bounds and its effective CellType is traversable.
     */
    [[nodiscard]] bool isTraversable(const core::GridPosition& pos) const noexcept;

    /**
     * @brief Returns true if pos is in bounds and currently occupied by a robot.
     */
    [[nodiscard]] bool isOccupied(const core::GridPosition& pos) const noexcept;

    /**
     * @brief Returns the RobotId occupying pos, or std::nullopt if unoccupied/out of bounds.
     */
    [[nodiscard]] std::optional<core::RobotId> occupantAt(const core::GridPosition& pos) const noexcept;

    /**
     * @brief Returns true if pos is traversable and either unoccupied or occupied by ignoringRobot.
     */
    [[nodiscard]] bool isWalkable(
        const core::GridPosition& pos,
        std::optional<core::RobotId> ignoringRobot = std::nullopt) const noexcept;

    /**
     * @brief Claims occupancy of pos for robotId.
     * @return false if robotId is invalid, pos is non-traversable, or pos is occupied.
     */
    bool occupy(const core::GridPosition& pos, core::RobotId robotId) noexcept;

    /**
     * @brief Releases occupancy of pos if it is currently held by robotId.
     */
    bool vacate(const core::GridPosition& pos, core::RobotId robotId) noexcept;

    /**
     * @brief Atomically transfers robotId's occupancy from one cell to another.
     *
     * Fails without modifying state if from is not occupied by robotId, or if to is not
     * walkable (ignoring robotId).
     */
    bool moveOccupant(
        const core::GridPosition& from,
        const core::GridPosition& to,
        core::RobotId robotId) noexcept;

    /**
     * @brief Returns 4-connected neighbor coordinates that satisfy traversability (and optionally occupancy).
     */
    [[nodiscard]] std::vector<core::GridPosition> getTraversableNeighbors(
        const core::GridPosition& pos,
        bool ignoreOccupancy = true,
        std::optional<core::RobotId> ignoringRobot = std::nullopt) const;

    /**
     * @brief Returns all grid coordinates whose effective CellType equals type.
     */
    [[nodiscard]] std::vector<core::GridPosition> findCellsOfType(core::CellType type) const;

    /**
     * @brief Returns true if pos is traversable and has >= 3 traversable cardinal neighbors.
     */
    [[nodiscard]] bool isIntersection(const core::GridPosition& pos) const noexcept;

    /**
     * @brief Clears all dynamic TemporaryObstacle overlays across the grid.
     * @return Number of obstacles removed.
     */
    std::size_t clearTemporaryObstacles() noexcept;

    /**
     * @brief Renders the current map state (plus optional robot markers) as an ASCII string.
     */
    [[nodiscard]] std::string toAscii(
        const std::vector<std::pair<core::GridPosition, core::RobotId>>& robots = {}) const;

private:
    [[nodiscard]] std::size_t toIndex(const core::GridPosition& pos) const noexcept;

    core::GridDimensions dimensions_{};
    std::vector<core::CellType> baseCells_{};
    std::vector<bool> temporaryObstacles_{};
    std::vector<std::optional<core::RobotId>> occupancy_{};
};

} // namespace warehousemind::world
