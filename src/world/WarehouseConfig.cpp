#include "warehousemind/world/WarehouseConfig.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace warehousemind::world {

namespace {

std::string trimWhitespace(std::string_view input) {
    std::size_t begin = 0;
    while (begin < input.size() && std::isspace(static_cast<unsigned char>(input[begin]))) {
        ++begin;
    }
    std::size_t end = input.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(input[end - 1]))) {
        --end;
    }
    return std::string{input.substr(begin, end - begin)};
}

bool isCommentOrBlank(std::string_view trimmedLine) noexcept {
    if (trimmedLine.empty()) {
        return true;
    }
    if (trimmedLine.front() == ';') {
        return true;
    }
    return trimmedLine.size() >= 2 && trimmedLine[0] == '/' && trimmedLine[1] == '/';
}

} // namespace

bool WarehouseConfig::isValid() const noexcept {
    if (!dimensions.isValid()) {
        return false;
    }
    const auto expectedSize =
        static_cast<std::size_t>(dimensions.width) * static_cast<std::size_t>(dimensions.height);
    return cells.size() == expectedSize;
}

WarehouseConfig WarehouseConfig::createEmpty(int width, int height, bool withBorderWalls) {
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument("WarehouseConfig dimensions must be strictly positive.");
    }

    WarehouseConfig config;
    config.dimensions = core::GridDimensions{width, height};
    config.cells.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height),
                        core::CellType::Empty);

    if (withBorderWalls) {
        for (int x = 0; x < width; ++x) {
            config.cells[static_cast<std::size_t>(x)] = core::CellType::Wall;
            config.cells[static_cast<std::size_t>((height - 1) * width + x)] = core::CellType::Wall;
        }
        for (int y = 0; y < height; ++y) {
            config.cells[static_cast<std::size_t>(y * width)] = core::CellType::Wall;
            config.cells[static_cast<std::size_t>(y * width + (width - 1))] = core::CellType::Wall;
        }
    }

    return config;
}

std::optional<WarehouseConfig> WarehouseConfig::fromAsciiLines(
    const std::vector<std::string>& lines,
    std::string* errorOut) {
    std::vector<std::string> mapRows;
    mapRows.reserve(lines.size());

    for (const std::string& rawLine : lines) {
        std::string trimmed = trimWhitespace(rawLine);
        if (!isCommentOrBlank(trimmed)) {
            mapRows.push_back(std::move(trimmed));
        }
    }

    if (mapRows.empty()) {
        if (errorOut) {
            *errorOut = "Warehouse map contains no non-empty layout rows.";
        }
        return std::nullopt;
    }

    const int width = static_cast<int>(mapRows.front().size());
    const int height = static_cast<int>(mapRows.size());
    if (width <= 0) {
        if (errorOut) {
            *errorOut = "Warehouse map row width must be positive.";
        }
        return std::nullopt;
    }

    WarehouseConfig config;
    config.dimensions = core::GridDimensions{width, height};
    config.cells.reserve(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));

    for (int y = 0; y < height; ++y) {
        const std::string& row = mapRows[static_cast<std::size_t>(y)];
        if (static_cast<int>(row.size()) != width) {
            if (errorOut) {
                std::ostringstream oss;
                oss << "Inconsistent row width at row " << y << ": expected " << width
                    << ", got " << row.size() << ".";
                *errorOut = oss.str();
            }
            return std::nullopt;
        }

        for (int x = 0; x < width; ++x) {
            const char ch = row[static_cast<std::size_t>(x)];
            const auto parsed = core::charToCellType(ch);
            if (!parsed.has_value()) {
                if (errorOut) {
                    std::ostringstream oss;
                    oss << "Invalid cell symbol '" << ch << "' at (" << x << ", " << y << ").";
                    *errorOut = oss.str();
                }
                return std::nullopt;
            }
            config.cells.push_back(*parsed);
        }
    }

    return config;
}

std::optional<WarehouseConfig> WarehouseConfig::fromFile(
    const std::filesystem::path& path,
    std::string* errorOut) {
    std::ifstream file(path);
    if (!file.is_open()) {
        if (errorOut) {
            *errorOut = "Unable to open warehouse map file: " + path.string();
        }
        return std::nullopt;
    }

    std::vector<std::string> lines;
    std::string line;
    while (std::getline(file, line)) {
        lines.push_back(std::move(line));
    }

    return fromAsciiLines(lines, errorOut);
}

} // namespace warehousemind::world
