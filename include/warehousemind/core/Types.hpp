#pragma once

#include <compare>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string_view>

namespace warehousemind::core {

/**
 * @brief Strongly typed unique identifier for a robot within the simulation.
 *
 * Value 0 is reserved as the invalid sentinel identifier.
 */
struct RobotId {
    std::uint32_t value{0};

    constexpr RobotId() noexcept = default;
    explicit constexpr RobotId(std::uint32_t rawValue) noexcept : value(rawValue) {}

    [[nodiscard]] constexpr bool isValid() const noexcept { return value != 0; }
    [[nodiscard]] constexpr auto operator<=>(const RobotId&) const noexcept = default;
};

inline constexpr RobotId kInvalidRobotId{0};

/**
 * @brief Discrete 2D coordinate in warehouse grid space.
 *
 * Origin (0, 0) is the top-left cell; +x points right (column), +y points down (row).
 */
struct GridPosition {
    int x{0};
    int y{0};

    [[nodiscard]] constexpr auto operator<=>(const GridPosition&) const noexcept = default;

    /**
     * @brief Computes the L1 (Manhattan) distance to another grid cell.
     */
    [[nodiscard]] constexpr int manhattanDistance(const GridPosition& other) const noexcept {
        const int dx = (x >= other.x) ? (x - other.x) : (other.x - x);
        const int dy = (y >= other.y) ? (y - other.y) : (other.y - y);
        return dx + dy;
    }
};

/**
 * @brief Dimensions of a 2D warehouse grid.
 */
struct GridDimensions {
    int width{0};
    int height{0};

    [[nodiscard]] constexpr bool isValid() const noexcept {
        return width > 0 && height > 0;
    }

    [[nodiscard]] constexpr auto operator<=>(const GridDimensions&) const noexcept = default;
};

/**
 * @brief Semantic classification of a single cell on the warehouse floor.
 */
enum class CellType : std::uint8_t {
    Empty = 0,
    Shelf,
    Wall,
    PickupStation,
    DropOffStation,
    ChargingStation,
    TemporaryObstacle
};

/**
 * @brief Operational state of an autonomous warehouse robot.
 */
enum class RobotStatus : std::uint8_t {
    Idle = 0,
    Moving,
    Waiting,
    Charging,
    Blocked,
    OutOfBattery
};

/**
 * @brief Task urgency classification used in multi-robot priority arbitration.
 */
enum class TaskUrgency : std::uint8_t {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
};

/**
 * @brief Measurable runtime telemetry for collisions, waiting, replanning, and deadlocks.
 */
struct SimulationMetrics {
    std::uint64_t totalSteps{0};
    std::uint64_t vertexCollisions{0};
    std::uint64_t edgeSwapCollisions{0};
    std::uint64_t waitEvents{0};
    std::uint64_t replanEvents{0};
    std::uint64_t deadlocksDetected{0};
    std::uint64_t deadlocksResolved{0};
    std::uint64_t maxWaitingDuration{0};
    std::uint64_t obstacleDetections{0};
    std::uint64_t congestionEvents{0};
    std::uint64_t intersectionArbitrations{0};
    std::size_t activeCongestedCells{0};

    [[nodiscard]] constexpr std::uint64_t totalCollisions() const noexcept {
        return vertexCollisions + edgeSwapCollisions;
    }
};

/**
 * @brief Battery consumption and recharging parameters for robots.
 */
struct BatteryModel {
    double drainPerCell{0.25};       ///< Percentage points consumed per traversed grid cell.
    double idleDrainPerSecond{0.01}; ///< Baseline percentage points consumed per second when idle.
    double chargeRatePerSecond{5.0}; ///< Percentage points restored per second on a ChargingStation.
    double lowBatteryThreshold{15.0};///< Percentage threshold below which battery is considered low.
};

/**
 * @brief Global simulation stepping and behavior configuration.
 */
struct SimulationConfig {
    double timestepSeconds{1.0};          ///< Fixed simulation delta time per step (must be > 0).
    bool enableAutoReplan{true};          ///< Automatically recompute paths when blocked by dynamic obstacles.
    bool allowChargingAtStation{true};    ///< Automatically recharge idle robots parked on a ChargingStation.
    bool enableSpaceTimeCoordination{true}; ///< Coordinate multi-robot routes using a space-time reservation table.
    std::uint64_t deadlockWaitThreshold{3}; ///< Consecutive wait/block steps before stalled-cluster deadlock check triggers.
    bool enableCongestionAwareRouting{true}; ///< Penalize high-traffic cells during route planning.
    double congestionPenaltyWeight{0.75};    ///< Extra path cost per unit of traffic density at a cell.
    double congestionAlertThreshold{2.5};    ///< Cell traffic density threshold considered congested.
    bool enableIntersectionPriority{true};   ///< Enforce priority-based admission at >=3-way junctions.
    std::size_t obstacleLookaheadSteps{3};   ///< Waypoints ahead to scan for dynamic obstacles each tick.
};

/**
 * @brief Returns true if a robot may drive onto or occupy a cell of this type.
 */
[[nodiscard]] constexpr bool isCellTraversable(CellType type) noexcept {
    switch (type) {
        case CellType::Empty:
        case CellType::PickupStation:
        case CellType::DropOffStation:
        case CellType::ChargingStation:
            return true;
        case CellType::Shelf:
        case CellType::Wall:
        case CellType::TemporaryObstacle:
            return false;
    }
    return false;
}

[[nodiscard]] std::string_view toString(CellType type) noexcept;
[[nodiscard]] std::string_view toString(RobotStatus status) noexcept;
[[nodiscard]] std::string_view toString(TaskUrgency urgency) noexcept;
[[nodiscard]] char cellTypeToChar(CellType type) noexcept;
[[nodiscard]] std::optional<CellType> charToCellType(char symbol) noexcept;

} // namespace warehousemind::core

namespace std {

template <>
struct hash<warehousemind::core::RobotId> {
    std::size_t operator()(const warehousemind::core::RobotId& id) const noexcept {
        return std::hash<std::uint32_t>{}(id.value);
    }
};

template <>
struct hash<warehousemind::core::GridPosition> {
    std::size_t operator()(const warehousemind::core::GridPosition& pos) const noexcept {
        const std::size_t h1 = std::hash<int>{}(pos.x);
        const std::size_t h2 = std::hash<int>{}(pos.y);
        return h1 ^ (h2 + 0x9e3779b97f4a7c15ULL + (h1 << 6) + (h1 >> 2));
    }
};

} // namespace std
