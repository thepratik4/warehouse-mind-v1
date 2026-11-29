#pragma once

#include "warehousemind/core/Types.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace warehousemind::core {

/**
 * @brief Semantic classification of simulation events emitted by the C++ engine.
 */
enum class SimulationEventType : std::uint8_t {
    RobotSpawned = 0,
    ObstaclePlaced,
    ObstacleRemoved,
    ObstacleDetected,
    RouteRecalculated,
    CongestionDetected,
    IntersectionArbitrated,
    DeadlockDetected,
    DeadlockResolved,
    OrderCreated,
    OrderAssigned,
    OrderPickedUp,
    OrderCompleted,
    OrderReassigned,
    ChargingStarted,
    ChargingCompleted,
    ChargingStationBlocked
};

[[nodiscard]] constexpr std::string_view toString(SimulationEventType type) noexcept {
    switch (type) {
        case SimulationEventType::RobotSpawned:
            return "RobotSpawned";
        case SimulationEventType::ObstaclePlaced:
            return "ObstaclePlaced";
        case SimulationEventType::ObstacleRemoved:
            return "ObstacleRemoved";
        case SimulationEventType::ObstacleDetected:
            return "ObstacleDetected";
        case SimulationEventType::RouteRecalculated:
            return "RouteRecalculated";
        case SimulationEventType::CongestionDetected:
            return "CongestionDetected";
        case SimulationEventType::IntersectionArbitrated:
            return "IntersectionArbitrated";
        case SimulationEventType::DeadlockDetected:
            return "DeadlockDetected";
        case SimulationEventType::DeadlockResolved:
            return "DeadlockResolved";
        case SimulationEventType::OrderCreated:
            return "OrderCreated";
        case SimulationEventType::OrderAssigned:
            return "OrderAssigned";
        case SimulationEventType::OrderPickedUp:
            return "OrderPickedUp";
        case SimulationEventType::OrderCompleted:
            return "OrderCompleted";
        case SimulationEventType::OrderReassigned:
            return "OrderReassigned";
        case SimulationEventType::ChargingStarted:
            return "ChargingStarted";
        case SimulationEventType::ChargingCompleted:
            return "ChargingCompleted";
        case SimulationEventType::ChargingStationBlocked:
            return "ChargingStationBlocked";
    }
    return "Unknown";
}

/**
 * @brief Structured, timestamped record of a notable simulation event.
 */
struct SimulationEvent {
    std::uint64_t id{0};
    std::uint64_t timestep{0};
    SimulationEventType type{SimulationEventType::RobotSpawned};
    std::optional<RobotId> robotId{};
    std::optional<std::uint32_t> orderId{};
    std::optional<GridPosition> position{};
    std::string message{};
};

/**
 * @brief Bounded chronological event log stored inside the simulation engine.
 */
class SimulationEventLog {
public:
    explicit SimulationEventLog(std::size_t maxEntries = 500) noexcept
        : maxEntries_(maxEntries > 0 ? maxEntries : 1) {}

    void record(
        std::uint64_t timestep,
        SimulationEventType type,
        std::string message,
        std::optional<RobotId> robotId = std::nullopt,
        std::optional<std::uint32_t> orderId = std::nullopt,
        std::optional<GridPosition> position = std::nullopt) {
        if (events_.size() >= maxEntries_) {
            events_.pop_front();
        }
        events_.push_back(SimulationEvent{
            nextEventId_++,
            timestep,
            type,
            robotId,
            orderId,
            position,
            std::move(message)
        });
    }

    [[nodiscard]] std::vector<SimulationEvent> recent(std::size_t limit = 100) const {
        if (limit == 0 || events_.empty()) {
            return {};
        }
        const std::size_t count = std::min(limit, events_.size());
        const auto startIt = events_.end() - static_cast<std::ptrdiff_t>(count);
        return std::vector<SimulationEvent>(startIt, events_.end());
    }

    [[nodiscard]] std::size_t size() const noexcept { return events_.size(); }

    void clear() noexcept {
        events_.clear();
        nextEventId_ = 1;
    }

private:
    std::size_t maxEntries_{500};
    std::uint64_t nextEventId_{1};
    std::deque<SimulationEvent> events_{};
};

} // namespace warehousemind::core
