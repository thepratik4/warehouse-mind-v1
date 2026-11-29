#pragma once

#include "warehousemind/core/Types.hpp"

#include <compare>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

namespace warehousemind::tasks {

/**
 * @brief Strongly typed unique identifier for a warehouse order.
 */
struct OrderId {
    std::uint32_t value{0};

    constexpr OrderId() noexcept = default;
    explicit constexpr OrderId(std::uint32_t rawValue) noexcept : value(rawValue) {}

    [[nodiscard]] constexpr bool isValid() const noexcept { return value != 0; }
    [[nodiscard]] constexpr auto operator<=>(const OrderId&) const noexcept = default;
};

inline constexpr OrderId kInvalidOrderId{0};

/**
 * @brief Strict lifecycle state of an autonomous warehouse order.
 *
 * Transitions follow:
 *   Created -> Queued -> Assigned -> Picking -> Delivering -> Completed
 * With reassignment returning an interrupted order from Assigned/Picking/Delivering
 * back to Queued.
 */
enum class OrderStatus : std::uint8_t {
    Created = 0,
    Queued,
    Assigned,
    Picking,
    Delivering,
    Completed
};

[[nodiscard]] std::string_view toString(OrderStatus status) noexcept;

/**
 * @brief Represents an autonomous warehouse pickup-and-delivery order.
 */
class Order {
public:
    /**
     * @brief Constructs an Order in the Created state.
     * @throws std::invalid_argument if id is invalid.
     */
    Order(
        OrderId id,
        core::TaskUrgency priority,
        core::GridPosition pickupLocation,
        core::GridPosition dropOffLocation,
        std::uint64_t creationTimestep);

    [[nodiscard]] OrderId id() const noexcept { return id_; }
    [[nodiscard]] core::TaskUrgency priority() const noexcept { return priority_; }
    [[nodiscard]] core::GridPosition pickupLocation() const noexcept { return pickupLocation_; }
    [[nodiscard]] core::GridPosition dropOffLocation() const noexcept { return dropOffLocation_; }
    [[nodiscard]] std::uint64_t creationTimestep() const noexcept { return creationTimestep_; }
    [[nodiscard]] OrderStatus status() const noexcept { return status_; }

    [[nodiscard]] std::optional<core::RobotId> assignedRobot() const noexcept {
        return assignedRobot_;
    }
    [[nodiscard]] std::optional<std::uint64_t> assignedTimestep() const noexcept {
        return assignedTimestep_;
    }
    [[nodiscard]] std::optional<std::uint64_t> pickingStartedTimestep() const noexcept {
        return pickingStartedTimestep_;
    }
    [[nodiscard]] std::optional<std::uint64_t> deliveringStartedTimestep() const noexcept {
        return deliveringStartedTimestep_;
    }
    [[nodiscard]] std::optional<std::uint64_t> completedTimestep() const noexcept {
        return completedTimestep_;
    }
    [[nodiscard]] std::uint32_t reassignmentCount() const noexcept { return reassignmentCount_; }

    [[nodiscard]] std::optional<std::uint64_t> completionDurationSteps() const noexcept;

    /**
     * @brief Transitions Created -> Queued.
     */
    bool markQueued() noexcept;

    /**
     * @brief Transitions Queued -> Assigned for robotId at timestep.
     */
    bool assignTo(core::RobotId robotId, std::uint64_t timestep) noexcept;

    /**
     * @brief Transitions Assigned -> Picking at timestep.
     */
    bool startPicking(std::uint64_t timestep) noexcept;

    /**
     * @brief Transitions Picking -> Delivering at timestep.
     */
    bool startDelivering(std::uint64_t timestep) noexcept;

    /**
     * @brief Transitions Delivering -> Completed at timestep.
     */
    bool markCompleted(std::uint64_t timestep) noexcept;

    /**
     * @brief Returns an interrupted order (Assigned, Picking, or Delivering) to Queued
     *        so another robot can execute it.
     *
     * If updatedPickup is provided (e.g. handoff position during Delivering), pickupLocation
     * is updated to that handoff coordinate.
     */
    bool requeueForReassignment(
        std::optional<core::GridPosition> updatedPickup = std::nullopt) noexcept;

private:
    OrderId id_{};
    core::TaskUrgency priority_{core::TaskUrgency::Normal};
    core::GridPosition pickupLocation_{};
    core::GridPosition dropOffLocation_{};
    std::uint64_t creationTimestep_{0};
    OrderStatus status_{OrderStatus::Created};

    std::optional<core::RobotId> assignedRobot_{std::nullopt};
    std::optional<std::uint64_t> assignedTimestep_{std::nullopt};
    std::optional<std::uint64_t> pickingStartedTimestep_{std::nullopt};
    std::optional<std::uint64_t> deliveringStartedTimestep_{std::nullopt};
    std::optional<std::uint64_t> completedTimestep_{std::nullopt};
    std::uint32_t reassignmentCount_{0};
};

} // namespace warehousemind::tasks

namespace std {

template <>
struct hash<warehousemind::tasks::OrderId> {
    std::size_t operator()(const warehousemind::tasks::OrderId& id) const noexcept {
        return std::hash<std::uint32_t>{}(id.value);
    }
};

} // namespace std
