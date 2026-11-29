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
option(WAREHOUSEMIND_BUILD_PYTHON_BINDINGS "Build pybind11 Python bindings for WarehouseMind" ON)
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
    src/engine/SimulationController.cpp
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

# Reproducible benchmark executable
add_executable(warehousemind_benchmark
    src/app/benchmark.cpp
)

target_link_libraries(warehousemind_benchmark
    PRIVATE
        WarehouseMind::Core
)

target_compile_definitions(warehousemind_benchmark
    PRIVATE
        WAREHOUSEMIND_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

if(MSVC)
    target_compile_options(warehousemind_app PRIVATE /W4 /permissive-)
    target_compile_options(warehousemind_benchmark PRIVATE /W4 /permissive-)
    if(WAREHOUSEMIND_WARNINGS_AS_ERRORS)
        target_compile_options(warehousemind_app PRIVATE /WX)
        target_compile_options(warehousemind_benchmark PRIVATE /WX)
    endif()
else()
    target_compile_options(warehousemind_app PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(warehousemind_benchmark PRIVATE -Wall -Wextra -Wpedantic)
    if(WAREHOUSEMIND_WARNINGS_AS_ERRORS)
        target_compile_options(warehousemind_app PRIVATE -Werror)
        target_compile_options(warehousemind_benchmark PRIVATE -Werror)
    endif()
endif()

if(WAREHOUSEMIND_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(WAREHOUSEMIND_BUILD_PYTHON_BINDINGS)
    find_package(Python3 COMPONENTS Interpreter Development REQUIRED)
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" -m pybind11 --cmakedir
        OUTPUT_VARIABLE PYBIND11_CMAKE_DIR
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(PYBIND11_CMAKE_DIR)
        list(APPEND CMAKE_PREFIX_PATH "${PYBIND11_CMAKE_DIR}")
    endif()

    find_package(pybind11 CONFIG QUIET)
    if(NOT pybind11_FOUND)
        include(FetchContent)
        FetchContent_Declare(
            pybind11
            GIT_REPOSITORY https://github.com/pybind/pybind11.git
            GIT_TAG        v2.13.6
            GIT_SHALLOW    TRUE
        )
        FetchContent_MakeAvailable(pybind11)
    endif()

    pybind11_add_module(warehousemind_py
        src/python/bindings.cpp
    )

    target_link_libraries(warehousemind_py
        PRIVATE
            WarehouseMind::Core
    )

    set_target_properties(warehousemind_py PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/python"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/python"
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/python"
    )

    if(MINGW)
        target_compile_options(warehousemind_py PRIVATE -Wa,-mbig-obj)
        target_link_options(warehousemind_py PRIVATE
            -static
            -static-libgcc
            -static-libstdc++
        )
    endif()
endif()
