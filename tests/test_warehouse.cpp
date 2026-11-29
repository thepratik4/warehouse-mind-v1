#include "warehousemind/core/Types.hpp"
#include "warehousemind/world/Warehouse.hpp"
#include "warehousemind/world/WarehouseConfig.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <stdexcept>
#include <vector>

namespace {

using namespace warehousemind::core;
using namespace warehousemind::world;

TEST(WarehouseConfigTest, ParsesValidAsciiLayoutWithAllCellTypes) {
    const std::vector<std::string> lines = {
        "; Comment line ignored",
        "// Another comment",
        "#####",
        "#P.D#",
        "#SXC#",
        "#####"
    };

    std::string error;
    const auto cfg = WarehouseConfig::fromAsciiLines(lines, &error);
    ASSERT_TRUE(cfg.has_value()) << error;
    EXPECT_EQ(cfg->dimensions.width, 5);
    EXPECT_EQ(cfg->dimensions.height, 4);
    EXPECT_TRUE(cfg->isValid());

    Warehouse warehouse(*cfg);
    EXPECT_EQ(warehouse.getCell({0, 0}), CellType::Wall);
    EXPECT_EQ(warehouse.getCell({1, 1}), CellType::PickupStation);
    EXPECT_EQ(warehouse.getCell({2, 1}), CellType::Empty);
    EXPECT_EQ(warehouse.getCell({3, 1}), CellType::DropOffStation);
    EXPECT_EQ(warehouse.getCell({1, 2}), CellType::Shelf);
    EXPECT_EQ(warehouse.getCell({2, 2}), CellType::TemporaryObstacle);
    EXPECT_EQ(warehouse.getCell({3, 2}), CellType::ChargingStation);
}

TEST(WarehouseConfigTest, RejectsMalformedAsciiLayouts) {
    EXPECT_FALSE(WarehouseConfig::fromAsciiLines({"##", "#"}).has_value());
    EXPECT_FALSE(WarehouseConfig::fromAsciiLines({"#?#"}).has_value());
    EXPECT_FALSE(WarehouseConfig::fromAsciiLines({"; only comments"}).has_value());
}

TEST(WarehouseConfigTest, LoadsConfigured30x30MapFile) {
    const std::filesystem::path mapPath =
        std::filesystem::path(WAREHOUSEMIND_SOURCE_DIR) / "config" / "warehouse_30x30.map";
    std::string error;
    const auto cfg = WarehouseConfig::fromFile(mapPath, &error);
    ASSERT_TRUE(cfg.has_value()) << error;
    EXPECT_EQ(cfg->dimensions.width, 30);
    EXPECT_EQ(cfg->dimensions.height, 30);
}

TEST(WarehouseTest, ValidatesBoundsAndInvalidDimensions) {
    EXPECT_THROW(Warehouse(0, 5), std::invalid_argument);
    EXPECT_THROW(Warehouse(5, -1), std::invalid_argument);

    Warehouse warehouse(5, 5, CellType::Empty);
    EXPECT_TRUE(warehouse.isInside({0, 0}));
    EXPECT_TRUE(warehouse.isInside({4, 4}));
    EXPECT_FALSE(warehouse.isInside({-1, 0}));
    EXPECT_FALSE(warehouse.isInside({5, 0}));
    EXPECT_FALSE(warehouse.isInside({0, 5}));
    EXPECT_EQ(warehouse.getCell({-1, 2}), std::nullopt);
    EXPECT_FALSE(warehouse.setCell({5, 2}, CellType::Wall));
}

TEST(WarehouseTest, EnforcesOccupancyAndCellTraversability) {
    Warehouse warehouse(5, 5, CellType::Empty);
    ASSERT_TRUE(warehouse.setCell({2, 2}, CellType::Shelf));
    EXPECT_FALSE(warehouse.isTraversable({2, 2}));
    EXPECT_FALSE(warehouse.occupy({2, 2}, RobotId{1}));

    const RobotId r1{1};
    const RobotId r2{2};
    EXPECT_TRUE(warehouse.occupy({1, 1}, r1));
    EXPECT_TRUE(warehouse.isOccupied({1, 1}));
    EXPECT_EQ(warehouse.occupantAt({1, 1}), r1);
    EXPECT_FALSE(warehouse.occupy({1, 1}, r2));
    EXPECT_FALSE(warehouse.setCell({1, 1}, CellType::Wall));

    // Atomic move transfers occupancy safely
    EXPECT_TRUE(warehouse.moveOccupant({1, 1}, {1, 2}, r1));
    EXPECT_FALSE(warehouse.isOccupied({1, 1}));
    EXPECT_EQ(warehouse.occupantAt({1, 2}), r1);

    // Moving into non-traversable cell fails without corrupting occupancy
    EXPECT_FALSE(warehouse.moveOccupant({1, 2}, {2, 2}, r1));
    EXPECT_EQ(warehouse.occupantAt({1, 2}), r1);
}

TEST(WarehouseTest, TemporaryObstacleRestoresUnderlyingStationCell) {
    Warehouse warehouse(4, 4, CellType::Empty);
    ASSERT_TRUE(warehouse.setCell({2, 2}, CellType::PickupStation));

    EXPECT_TRUE(warehouse.placeTemporaryObstacle({2, 2}));
    EXPECT_EQ(warehouse.getCell({2, 2}), CellType::TemporaryObstacle);
    EXPECT_FALSE(warehouse.isTraversable({2, 2}));

    EXPECT_TRUE(warehouse.removeTemporaryObstacle({2, 2}));
    EXPECT_EQ(warehouse.getCell({2, 2}), CellType::PickupStation);
    EXPECT_TRUE(warehouse.isTraversable({2, 2}));
}

} // namespace
