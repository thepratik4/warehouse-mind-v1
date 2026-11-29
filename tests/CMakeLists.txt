include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
    GIT_SHALLOW    TRUE
)

# Prevent GoogleTest from overriding the parent project's compiler/linker settings on Windows
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)

add_executable(warehousemind_tests
    test_warehouse.cpp
    test_pathfinder.cpp
    test_robot.cpp
    test_simulation_engine.cpp
    test_multi_agent_coordination.cpp
    test_task_scheduler.cpp
    test_advanced_navigation.cpp
)

target_link_libraries(warehousemind_tests
    PRIVATE
        WarehouseMind::Core
        GTest::gtest_main
)

target_compile_definitions(warehousemind_tests
    PRIVATE
        WAREHOUSEMIND_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

if(MSVC)
    target_compile_options(warehousemind_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(warehousemind_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GoogleTest)
gtest_discover_tests(warehousemind_tests)
