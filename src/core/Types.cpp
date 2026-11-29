#include "warehousemind/core/Types.hpp"

namespace warehousemind::core {

std::string_view toString(CellType type) noexcept {
    switch (type) {
        case CellType::Empty:
            return "Empty";
        case CellType::Shelf:
            return "Shelf";
        case CellType::Wall:
            return "Wall";
        case CellType::PickupStation:
            return "PickupStation";
        case CellType::DropOffStation:
            return "DropOffStation";
        case CellType::ChargingStation:
            return "ChargingStation";
        case CellType::TemporaryObstacle:
            return "TemporaryObstacle";
    }
    return "Unknown";
}

std::string_view toString(RobotStatus status) noexcept {
    switch (status) {
        case RobotStatus::Idle:
            return "Idle";
        case RobotStatus::Moving:
            return "Moving";
        case RobotStatus::Waiting:
            return "Waiting";
        case RobotStatus::Charging:
            return "Charging";
        case RobotStatus::Blocked:
            return "Blocked";
        case RobotStatus::OutOfBattery:
            return "OutOfBattery";
    }
    return "Unknown";
}

std::string_view toString(TaskUrgency urgency) noexcept {
    switch (urgency) {
        case TaskUrgency::Low:
            return "Low";
        case TaskUrgency::Normal:
            return "Normal";
        case TaskUrgency::High:
            return "High";
        case TaskUrgency::Critical:
            return "Critical";
    }
    return "Unknown";
}

char cellTypeToChar(CellType type) noexcept {
    switch (type) {
        case CellType::Empty:
            return '.';
        case CellType::Shelf:
            return 'S';
        case CellType::Wall:
            return '#';
        case CellType::PickupStation:
            return 'P';
        case CellType::DropOffStation:
            return 'D';
        case CellType::ChargingStation:
            return 'C';
        case CellType::TemporaryObstacle:
            return 'X';
    }
    return '?';
}

std::optional<CellType> charToCellType(char symbol) noexcept {
    switch (symbol) {
        case '.':
            return CellType::Empty;
        case 'S':
            return CellType::Shelf;
        case '#':
            return CellType::Wall;
        case 'P':
            return CellType::PickupStation;
        case 'D':
            return CellType::DropOffStation;
        case 'C':
            return CellType::ChargingStation;
        case 'X':
            return CellType::TemporaryObstacle;
        default:
            return std::nullopt;
    }
}

} // namespace warehousemind::core
