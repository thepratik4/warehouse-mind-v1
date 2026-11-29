#pragma once

#include "warehousemind/core/Types.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace warehousemind::engine {

/**
 * @brief Immutable per-robot state snapshot emitted at the end of each simulation step.
 */
struct RobotSnapshot {
    core::RobotId id{};
    core::GridPosition position{};
    std::optional<core::GridPosition> destination{};
    double batteryPercentage{0.0};
    double movementSpeed{0.0};
    core::RobotStatus status{core::RobotStatus::Idle};
    core::TaskUrgency urgency{core::TaskUrgency::Normal};
    std::uint64_t waitingSteps{0};
    std::size_t remainingWaypoints{0};
};

/**
 * @brief Aggregate state snapshot emitted by SimulationEngine after advancing one timestep.
 */
struct StepSummary {
    std::uint64_t timestep{0};
    double simulationTimeSeconds{0.0};
    std::vector<RobotSnapshot> robots{};
    core::SimulationMetrics metrics{};
};

/**
 * @brief Frontend-agnostic observer interface for consuming simulation telemetry.
 *
 * Future CLI printers, loggers, WebSocket publishers, or visualization adapters
 * can implement this interface without coupling to SimulationEngine internals.
 */
class ISimulationObserver {
public:
    virtual ~ISimulationObserver() = default;

    virtual void onStepCompleted(const StepSummary& summary) = 0;
};

} // namespace warehousemind::engine
