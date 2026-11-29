#include "warehousemind/tasks/Order.hpp"

#include <stdexcept>

namespace warehousemind::tasks {

std::string_view toString(OrderStatus status) noexcept {
    switch (status) {
        case OrderStatus::Created:
            return "Created";
        case OrderStatus::Queued:
            return "Queued";
        case OrderStatus::Assigned:
            return "Assigned";
        case OrderStatus::Picking:
            return "Picking";
        case OrderStatus::Delivering:
            return "Delivering";
        case OrderStatus::Completed:
            return "Completed";
    }
    return "Unknown";
}

Order::Order(
    OrderId id,
    core::TaskUrgency priority,
    core::GridPosition pickupLocation,
    core::GridPosition dropOffLocation,
    std::uint64_t creationTimestep)
    : id_(id),
      priority_(priority),
      pickupLocation_(pickupLocation),
      dropOffLocation_(dropOffLocation),
      creationTimestep_(creationTimestep) {
    if (!id_.isValid()) {
        throw std::invalid_argument("Order requires a valid non-zero OrderId.");
    }
}

std::optional<std::uint64_t> Order::completionDurationSteps() const noexcept {
    if (!completedTimestep_.has_value()) {
        return std::nullopt;
    }
    return *completedTimestep_ - creationTimestep_;
}

bool Order::markQueued() noexcept {
    if (status_ != OrderStatus::Created) {
        return false;
    }
    status_ = OrderStatus::Queued;
    return true;
}

bool Order::assignTo(core::RobotId robotId, std::uint64_t timestep) noexcept {
    if (status_ != OrderStatus::Queued || !robotId.isValid()) {
        return false;
    }
    assignedRobot_ = robotId;
    assignedTimestep_ = timestep;
    status_ = OrderStatus::Assigned;
    return true;
}

bool Order::startPicking(std::uint64_t timestep) noexcept {
    if (status_ != OrderStatus::Assigned) {
        return false;
    }
    pickingStartedTimestep_ = timestep;
    status_ = OrderStatus::Picking;
    return true;
}

bool Order::startDelivering(std::uint64_t timestep) noexcept {
    if (status_ != OrderStatus::Picking) {
        return false;
    }
    deliveringStartedTimestep_ = timestep;
    status_ = OrderStatus::Delivering;
    return true;
}

bool Order::markCompleted(std::uint64_t timestep) noexcept {
    if (status_ != OrderStatus::Delivering) {
        return false;
    }
    completedTimestep_ = timestep;
    status_ = OrderStatus::Completed;
    return true;
}

bool Order::requeueForReassignment(
    std::optional<core::GridPosition> updatedPickup) noexcept {
    if (status_ != OrderStatus::Assigned &&
        status_ != OrderStatus::Picking &&
        status_ != OrderStatus::Delivering) {
        return false;
    }

    if (updatedPickup.has_value()) {
        pickupLocation_ = *updatedPickup;
    }

    assignedRobot_.reset();
    assignedTimestep_.reset();
    pickingStartedTimestep_.reset();
    deliveringStartedTimestep_.reset();
    ++reassignmentCount_;
    status_ = OrderStatus::Queued;
    return true;
}

} // namespace warehousemind::tasks
