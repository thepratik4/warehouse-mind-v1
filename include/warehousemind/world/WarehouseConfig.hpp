#pragma once

#include "warehousemind/core/Types.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace warehousemind::world {

/**
 * @brief Immutable-ready configuration payload used to construct a Warehouse grid.
 *
 * Cells are stored in row-major order: index = y * dimensions.width + x.
 */
struct WarehouseConfig {
    core::GridDimensions dimensions{};
    std::vector<core::CellType> cells{};

    /**
     * @brief Validates that dimensions are positive and cell storage matches width * height.
     */
    [[nodiscard]] bool isValid() const noexcept;

    /**
     * @brief Creates a rectangular warehouse filled with Empty floor cells and optional border walls.
     */
    [[nodiscard]] static WarehouseConfig createEmpty(
        int width,
        int height,
        bool withBorderWalls = true);

    /**
     * @brief Parses a warehouse layout from ASCII map rows.
     *
     * Legend:
     *   '.' = Empty floor
     *   '#' = Wall
     *   'S' = Shelf
     *   'P' = PickupStation
     *   'D' = DropOffStation
     *   'C' = ChargingStation
     *   'X' = TemporaryObstacle
     *
     * Blank lines and lines starting with ';' or "//" are ignored as comments.
     */
    [[nodiscard]] static std::optional<WarehouseConfig> fromAsciiLines(
        const std::vector<std::string>& lines,
        std::string* errorOut = nullptr);

    /**
     * @brief Loads and parses a warehouse layout file from disk.
     */
    [[nodiscard]] static std::optional<WarehouseConfig> fromFile(
        const std::filesystem::path& path,
        std::string* errorOut = nullptr);
};

} // namespace warehousemind::world
