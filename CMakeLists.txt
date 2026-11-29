cmake_minimum_required(VERSION 3.20)

project(WarehouseMind
    VERSION 0.1.0
    DESCRIPTION "Modular multi-agent autonomous warehouse simulation engine in C++20"
    LANGUAGES CXX
)

# Enforce C++20 across all targets without compiler extensions
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json for tooling and static analyzers
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(WAREHOUSEMIND_BUILD_TESTS "Build WarehouseMind GoogleTest unit tests" ON)
option(WAREHOUSEMIND_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# Core simulation engine library (completely decoupled from UI/frontend)
add_library(warehousemind_core STATIC
    src/core/Types.cpp
    src/world/WarehouseConfig.cpp
    src/world/Warehouse.cpp
    src/navigation/AStarPathfinder.cpp
    src/navigation/ReservationTable.cpp
    src/navigation/SpaceTimeAStar.cpp
    src/agents/Robot.cpp
    src/tasks/Order.cpp
    src/tasks/TaskScheduler.cpp
    src/engine/ConsoleVisualizer.cpp
    src/engine/SimulationEngine.cpp
)

add_library(WarehouseMind::Core ALIAS warehousemind_core)

target_include_directories(warehousemind_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_compile_features(warehousemind_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(warehousemind_core PRIVATE /W4 /permissive-)
    if(WAREHOUSEMIND_WARNINGS_AS_ERRORS)
        target_compile_options(warehousemind_core PRIVATE /WX)
    endif()
else()
    target_compile_options(warehousemind_core PRIVATE -Wall -Wextra -Wpedantic)
    if(WAREHOUSEMIND_WARNINGS_AS_ERRORS)
        target_compile_options(warehousemind_core PRIVATE -Werror)
    endif()
endif()

# Standalone CLI demonstration executable
add_executable(warehousemind_app
    src/app/main.cpp
)

target_link_libraries(warehousemind_app
    PRIVATE
        WarehouseMind::Core
)

target_compile_definitions(warehousemind_app
    PRIVATE
        WAREHOUSEMIND_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

if(MSVC)
    target_compile_options(warehousemind_app PRIVATE /W4 /permissive-)
    if(WAREHOUSEMIND_WARNINGS_AS_ERRORS)
        target_compile_options(warehousemind_app PRIVATE /WX)
    endif()
else()
    target_compile_options(warehousemind_app PRIVATE -Wall -Wextra -Wpedantic)
    if(WAREHOUSEMIND_WARNINGS_AS_ERRORS)
        target_compile_options(warehousemind_app PRIVATE -Werror)
    endif()
endif()

if(WAREHOUSEMIND_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
