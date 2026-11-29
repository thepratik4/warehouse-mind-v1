#include "warehousemind/navigation/ReservationTable.hpp"

namespace warehousemind::navigation {

bool ReservationTable::isVertexAvailable(
    const core::GridPosition& pos,
    std::uint64_t timestep,
    std::optional<core::RobotId> ignoringRobot) const noexcept {
    const auto tIt = vertexReservations_.find(timestep);
    if (tIt != vertexReservations_.end()) {
        const auto posIt = tIt->second.find(pos);
        if (posIt != tIt->second.end()) {
            if (!ignoringRobot.has_value() || posIt->second != *ignoringRobot) {
                return false;
            }
        }
    }

    const auto holdIt = stationaryHolds_.find(pos);
    if (holdIt != stationaryHolds_.end()) {
        const bool sameRobot = ignoringRobot.has_value() && holdIt->second.robotId == *ignoringRobot;
        if (!sameRobot && timestep >= holdIt->second.fromTimestep) {
            return false;
        }
    }

    return true;
}

bool ReservationTable::isEdgeAvailable(
    const core::GridPosition& from,
    const core::GridPosition& to,
    std::uint64_t timestep,
    std::optional<core::RobotId> ignoringRobot) const noexcept {
    if (from == to) {
        return true;
    }

    const auto tIt = edgeReservations_.find(timestep);
    if (tIt == edgeReservations_.end()) {
        return true;
    }

    // Prevent head-on edge swapping: reverse edge to -> from at the same transition timestep
    const auto revIt = tIt->second.find(DirectedEdge{to, from});
    if (revIt != tIt->second.end()) {
        if (!ignoringRobot.has_value() || revIt->second != *ignoringRobot) {
            return false;
        }
    }

    const auto sameIt = tIt->second.find(DirectedEdge{from, to});
    if (sameIt != tIt->second.end()) {
        if (!ignoringRobot.has_value() || sameIt->second != *ignoringRobot) {
            return false;
        }
    }

    return true;
}

bool ReservationTable::isAvailableFrom(
    const core::GridPosition& pos,
    std::uint64_t fromTimestep,
    std::optional<core::RobotId> ignoringRobot) const noexcept {
    const auto holdIt = stationaryHolds_.find(pos);
    if (holdIt != stationaryHolds_.end()) {
        const bool sameRobot = ignoringRobot.has_value() && holdIt->second.robotId == *ignoringRobot;
        if (!sameRobot) {
            return false;
        }
    }

    for (const auto& [t, cellMap] : vertexReservations_) {
        if (t < fromTimestep) {
            continue;
        }
        const auto posIt = cellMap.find(pos);
        if (posIt != cellMap.end()) {
            if (!ignoringRobot.has_value() || posIt->second != *ignoringRobot) {
                return false;
            }
        }
    }

    return true;
}

bool ReservationTable::hasStationaryHold(
    const core::GridPosition& pos,
    std::uint64_t upToTimestep,
    std::optional<core::RobotId> ignoringRobot) const noexcept {
    const auto holdIt = stationaryHolds_.find(pos);
    if (holdIt == stationaryHolds_.end()) {
        return false;
    }
    const bool sameRobot =
        ignoringRobot.has_value() && holdIt->second.robotId == *ignoringRobot;
    return !sameRobot && holdIt->second.fromTimestep <= upToTimestep;
}

bool ReservationTable::reserveVertex(
    core::RobotId robotId,
    const core::GridPosition& pos,
    std::uint64_t timestep) {
    if (!robotId.isValid() || !isVertexAvailable(pos, timestep, robotId)) {
        return false;
    }
    vertexReservations_[timestep][pos] = robotId;
    return true;
}

bool ReservationTable::reserveEdge(
    core::RobotId robotId,
    const core::GridPosition& from,
    const core::GridPosition& to,
    std::uint64_t timestep) {
    if (!robotId.isValid()) {
        return false;
    }
    if (from == to) {
        return true;
    }
    if (!isEdgeAvailable(from, to, timestep, robotId)) {
        return false;
    }
    edgeReservations_[timestep][DirectedEdge{from, to}] = robotId;
    return true;
}

void ReservationTable::setStationaryHold(
    core::RobotId robotId,
    const core::GridPosition& pos,
    std::uint64_t fromTimestep) {
    if (!robotId.isValid()) {
        return;
    }
    for (auto it = stationaryHolds_.begin(); it != stationaryHolds_.end();) {
        if (it->second.robotId == robotId) {
            it = stationaryHolds_.erase(it);
        } else {
            ++it;
        }
    }
    stationaryHolds_[pos] = StationaryHold{robotId, fromTimestep};
}

bool ReservationTable::reserveTrajectory(
    core::RobotId robotId,
    const core::GridPosition& startPos,
    std::uint64_t startTimestep,
    std::span<const core::GridPosition> waypoints,
    bool holdAtEnd) {
    if (!robotId.isValid()) {
        return false;
    }

    clearRobotReservationsFrom(robotId, startTimestep);

    // Validate full trajectory before committing so failed reservations leave no partial debris
    if (!isVertexAvailable(startPos, startTimestep, robotId)) {
        return false;
    }
    core::GridPosition prev = startPos;
    for (std::size_t i = 0; i < waypoints.size(); ++i) {
        const std::uint64_t t = startTimestep + static_cast<std::uint64_t>(i);
        const core::GridPosition& next = waypoints[i];
        if (!isVertexAvailable(next, t + 1, robotId) ||
            !isEdgeAvailable(prev, next, t, robotId)) {
            return false;
        }
        prev = next;
    }

    const core::GridPosition finalPos = waypoints.empty() ? startPos : waypoints.back();
    const std::uint64_t endTimestep = startTimestep + static_cast<std::uint64_t>(waypoints.size());
    if (holdAtEnd && !isAvailableFrom(finalPos, endTimestep, robotId)) {
        return false;
    }

    // Commit validated reservations
    vertexReservations_[startTimestep][startPos] = robotId;
    prev = startPos;
    for (std::size_t i = 0; i < waypoints.size(); ++i) {
        const std::uint64_t t = startTimestep + static_cast<std::uint64_t>(i);
        const core::GridPosition& next = waypoints[i];
        vertexReservations_[t + 1][next] = robotId;
        if (prev != next) {
            edgeReservations_[t][DirectedEdge{prev, next}] = robotId;
        }
        prev = next;
    }

    if (holdAtEnd) {
        setStationaryHold(robotId, finalPos, endTimestep);
    }

    return true;
}

void ReservationTable::clearRobotReservations(core::RobotId robotId) {
    clearRobotReservationsFrom(robotId, 0);
}

void ReservationTable::clearRobotReservationsFrom(
    core::RobotId robotId,
    std::uint64_t fromTimestep) {
    for (auto tIt = vertexReservations_.begin(); tIt != vertexReservations_.end();) {
        if (tIt->first >= fromTimestep) {
            auto& cellMap = tIt->second;
            for (auto cIt = cellMap.begin(); cIt != cellMap.end();) {
                if (cIt->second == robotId) {
                    cIt = cellMap.erase(cIt);
                } else {
                    ++cIt;
                }
            }
            if (cellMap.empty()) {
                tIt = vertexReservations_.erase(tIt);
                continue;
            }
        }
        ++tIt;
    }

    for (auto tIt = edgeReservations_.begin(); tIt != edgeReservations_.end();) {
        if (tIt->first >= fromTimestep) {
            auto& edgeMap = tIt->second;
            for (auto eIt = edgeMap.begin(); eIt != edgeMap.end();) {
                if (eIt->second == robotId) {
                    eIt = edgeMap.erase(eIt);
                } else {
                    ++eIt;
                }
            }
            if (edgeMap.empty()) {
                tIt = edgeReservations_.erase(tIt);
                continue;
            }
        }
        ++tIt;
    }

    for (auto hIt = stationaryHolds_.begin(); hIt != stationaryHolds_.end();) {
        if (hIt->second.robotId == robotId) {
            hIt = stationaryHolds_.erase(hIt);
        } else {
            ++hIt;
        }
    }
}

void ReservationTable::pruneBefore(std::uint64_t minTimestep) {
    for (auto it = vertexReservations_.begin(); it != vertexReservations_.end();) {
        if (it->first < minTimestep) {
            it = vertexReservations_.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = edgeReservations_.begin(); it != edgeReservations_.end();) {
        if (it->first < minTimestep) {
            it = edgeReservations_.erase(it);
        } else {
            ++it;
        }
    }
}

void ReservationTable::clear() {
    vertexReservations_.clear();
    edgeReservations_.clear();
    stationaryHolds_.clear();
}

std::size_t ReservationTable::reservedVertexCount() const noexcept {
    std::size_t total = 0;
    for (const auto& [_, cellMap] : vertexReservations_) {
        total += cellMap.size();
    }
    return total;
}

} // namespace warehousemind::navigation
