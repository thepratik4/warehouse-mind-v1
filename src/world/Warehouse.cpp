#include "warehousemind/world/Warehouse.hpp"

#include <array>
#include <sstream>
#include <stdexcept>

namespace warehousemind::world {

namespace {

constexpr std::array<core::GridPosition, 4> kCardinalOffsets{{
    {0, -1}, // North
    {1, 0},  // East
    {0, 1},  // South
    {-1, 0}  // West
}};

} // namespace

Warehouse::Warehouse(const WarehouseConfig& config)
    : dimensions_(config.dimensions) {
    if (!config.isValid()) {
        throw std::invalid_argument("Cannot construct Warehouse from invalid WarehouseConfig.");
    }

    const std::size_t cellCount = config.cells.size();
    baseCells_.resize(cellCount, core::CellType::Empty);
    temporaryObstacles_.assign(cellCount, false);
    occupancy_.assign(cellCount, std::nullopt);

    for (std::size_t i = 0; i < cellCount; ++i) {
        if (config.cells[i] == core::CellType::TemporaryObstacle) {
            baseCells_[i] = core::CellType::Empty;
            temporaryObstacles_[i] = true;
        } else {
            baseCells_[i] = config.cells[i];
        }
    }
}

Warehouse::Warehouse(int width, int height, core::CellType defaultCell)
    : Warehouse([width, height, defaultCell]() {
          if (width <= 0 || height <= 0) {
              throw std::invalid_argument("Warehouse dimensions must be strictly positive.");
          }
          WarehouseConfig cfg;
          cfg.dimensions = core::GridDimensions{width, height};
          cfg.cells.assign(
              static_cast<std::size_t>(width) * static_cast<std::size_t>(height),
              defaultCell);
          return cfg;
      }()) {}

bool Warehouse::isInside(const core::GridPosition& pos) const noexcept {
    return pos.x >= 0 && pos.x < dimensions_.width &&
           pos.y >= 0 && pos.y < dimensions_.height;
}

std::size_t Warehouse::toIndex(const core::GridPosition& pos) const noexcept {
    return static_cast<std::size_t>(pos.y) * static_cast<std::size_t>(dimensions_.width) +
           static_cast<std::size_t>(pos.x);
}

std::optional<core::CellType> Warehouse::getCell(const core::GridPosition& pos) const noexcept {
    if (!isInside(pos)) {
        return std::nullopt;
    }
    const std::size_t idx = toIndex(pos);
    if (temporaryObstacles_[idx]) {
        return core::CellType::TemporaryObstacle;
    }
    return baseCells_[idx];
}

bool Warehouse::setCell(const core::GridPosition& pos, core::CellType type) noexcept {
    if (!isInside(pos)) {
        return false;
    }
    const std::size_t idx = toIndex(pos);
    if (!core::isCellTraversable(type) && occupancy_[idx].has_value()) {
        return false;
    }

    if (type == core::CellType::TemporaryObstacle) {
        if (!core::isCellTraversable(baseCells_[idx])) {
            baseCells_[idx] = core::CellType::Empty;
        }
        temporaryObstacles_[idx] = true;
    } else {
        baseCells_[idx] = type;
        temporaryObstacles_[idx] = false;
    }
    return true;
}

bool Warehouse::placeTemporaryObstacle(const core::GridPosition& pos) noexcept {
    if (!isInside(pos)) {
        return false;
    }
    const std::size_t idx = toIndex(pos);
    if (occupancy_[idx].has_value()) {
        return false;
    }
    if (temporaryObstacles_[idx] || !core::isCellTraversable(baseCells_[idx])) {
        return false;
    }
    temporaryObstacles_[idx] = true;
    return true;
}

bool Warehouse::removeTemporaryObstacle(const core::GridPosition& pos) noexcept {
    if (!isInside(pos)) {
        return false;
    }
    const std::size_t idx = toIndex(pos);
    if (!temporaryObstacles_[idx]) {
        return false;
    }
    temporaryObstacles_[idx] = false;
    return true;
}

bool Warehouse::isTraversable(const core::GridPosition& pos) const noexcept {
    const auto cell = getCell(pos);
    return cell.has_value() && core::isCellTraversable(*cell);
}

bool Warehouse::isOccupied(const core::GridPosition& pos) const noexcept {
    if (!isInside(pos)) {
        return false;
    }
    return occupancy_[toIndex(pos)].has_value();
}

std::optional<core::RobotId> Warehouse::occupantAt(const core::GridPosition& pos) const noexcept {
    if (!isInside(pos)) {
        return std::nullopt;
    }
    return occupancy_[toIndex(pos)];
}

bool Warehouse::isWalkable(
    const core::GridPosition& pos,
    std::optional<core::RobotId> ignoringRobot) const noexcept {
    if (!isTraversable(pos)) {
        return false;
    }
    const auto occupant = occupancy_[toIndex(pos)];
    if (!occupant.has_value()) {
        return true;
    }
    return ignoringRobot.has_value() && *occupant == *ignoringRobot;
}

bool Warehouse::occupy(const core::GridPosition& pos, core::RobotId robotId) noexcept {
    if (!robotId.isValid() || !isTraversable(pos)) {
        return false;
    }
    const std::size_t idx = toIndex(pos);
    if (occupancy_[idx].has_value()) {
        return false;
    }
    occupancy_[idx] = robotId;
    return true;
}

bool Warehouse::vacate(const core::GridPosition& pos, core::RobotId robotId) noexcept {
    if (!robotId.isValid() || !isInside(pos)) {
        return false;
    }
    const std::size_t idx = toIndex(pos);
    if (occupancy_[idx] != robotId) {
        return false;
    }
    occupancy_[idx] = std::nullopt;
    return true;
}

bool Warehouse::moveOccupant(
    const core::GridPosition& from,
    const core::GridPosition& to,
    core::RobotId robotId) noexcept {
    if (!robotId.isValid() || !isInside(from) || !isInside(to)) {
        return false;
    }
    const std::size_t fromIdx = toIndex(from);
    if (occupancy_[fromIdx] != robotId) {
        return false;
    }
    if (from == to) {
        return true;
    }
    if (!isWalkable(to, robotId)) {
        return false;
    }
    const std::size_t toIdx = toIndex(to);
    occupancy_[fromIdx] = std::nullopt;
    occupancy_[toIdx] = robotId;
    return true;
}

std::vector<core::GridPosition> Warehouse::getTraversableNeighbors(
    const core::GridPosition& pos,
    bool ignoreOccupancy,
    std::optional<core::RobotId> ignoringRobot) const {
    std::vector<core::GridPosition> neighbors;
    if (!isInside(pos)) {
        return neighbors;
    }
    neighbors.reserve(4);
    for (const auto& offset : kCardinalOffsets) {
        const core::GridPosition candidate{pos.x + offset.x, pos.y + offset.y};
        if (ignoreOccupancy) {
            if (isTraversable(candidate)) {
                neighbors.push_back(candidate);
            }
        } else {
            if (isWalkable(candidate, ignoringRobot)) {
                neighbors.push_back(candidate);
            }
        }
    }
    return neighbors;
}

std::vector<core::GridPosition> Warehouse::findCellsOfType(core::CellType type) const {
    std::vector<core::GridPosition> matches;
    for (int y = 0; y < dimensions_.height; ++y) {
        for (int x = 0; x < dimensions_.width; ++x) {
            const core::GridPosition pos{x, y};
            if (getCell(pos) == type) {
                matches.push_back(pos);
            }
        }
    }
    return matches;
}

bool Warehouse::isIntersection(const core::GridPosition& pos) const noexcept {
    if (!isTraversable(pos)) {
        return false;
    }
    int traversableNeighbors = 0;
    for (const auto& offset : kCardinalOffsets) {
        if (isTraversable(core::GridPosition{pos.x + offset.x, pos.y + offset.y})) {
            ++traversableNeighbors;
        }
    }
    return traversableNeighbors >= 3;
}

std::size_t Warehouse::clearTemporaryObstacles() noexcept {
    std::size_t removed = 0;
    for (std::size_t i = 0; i < temporaryObstacles_.size(); ++i) {
        if (temporaryObstacles_[i]) {
            temporaryObstacles_[i] = false;
            ++removed;
        }
    }
    return removed;
}

std::string Warehouse::toAscii(
    const std::vector<std::pair<core::GridPosition, core::RobotId>>& robots) const {
    std::vector<char> canvas(
        static_cast<std::size_t>(dimensions_.width) * static_cast<std::size_t>(dimensions_.height),
        '.');

    for (int y = 0; y < dimensions_.height; ++y) {
        for (int x = 0; x < dimensions_.width; ++x) {
            const core::GridPosition pos{x, y};
            const auto cell = getCell(pos);
            canvas[toIndex(pos)] = core::cellTypeToChar(cell.value_or(core::CellType::Empty));
        }
    }

    for (const auto& [pos, id] : robots) {
        if (isInside(pos)) {
            if (id.value >= 1 && id.value <= 9) {
                canvas[toIndex(pos)] = static_cast<char>('0' + id.value);
            } else {
                canvas[toIndex(pos)] = 'R';
            }
        }
    }

    std::ostringstream oss;
    for (int y = 0; y < dimensions_.height; ++y) {
        for (int x = 0; x < dimensions_.width; ++x) {
            oss << canvas[toIndex(core::GridPosition{x, y})];
        }
        if (y + 1 < dimensions_.height) {
            oss << '\n';
        }
    }
    return oss.str();
}

} // namespace warehousemind::world
