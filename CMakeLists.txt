cmake_minimum_required(VERSION 3.16)
project(farm_ring_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(FARM_CORE_SOURCES
    core/base/EventBus.cpp
    core/model/BoardModel.cpp
    core/model/RoadSlotModel.cpp
    core/layout/OmegaTrackPath.cpp
    core/layout/CircularLayout.cpp
    core/rule/RadialRingRefill.cpp
    core/rule/ChainCompactRefill.cpp
    core/rule/ParkingGridSource.cpp
    core/system/TrackSystem.cpp
    core/prop/PropRegistry.cpp
    core/command/Commands.cpp
    core/config/BuiltinLevels.cpp
    core/GameWorld.cpp
)

add_library(farm_core STATIC ${FARM_CORE_SOURCES})
target_include_directories(farm_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(farm_tests tests/core_tests.cpp)
target_link_libraries(farm_tests PRIVATE farm_core)

add_executable(level_validator tools/level_validator.cpp)
target_link_libraries(level_validator PRIVATE farm_core)

enable_testing()
add_test(NAME core_unit_tests COMMAND farm_tests)
add_test(NAME level_validation COMMAND level_validator)
