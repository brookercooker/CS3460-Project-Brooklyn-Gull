cmake_minimum_required(VERSION 3.20)
project(SystemObservabilityMonitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Everything except main.cpp lives in a library, so the program and the
# tests share the same code.
add_library(monitor_core
    src/CommandLineParser.cpp
    src/CpuCollector.cpp
    src/MemoryCollector.cpp
    src/MetricsCalculator.cpp
    src/MonitorApp.cpp
    src/ProcessCollector.cpp
    src/ProcessSorter.cpp
    src/Reporter.cpp
    src/SnapshotCollector.cpp
    src/SortStrategy.cpp
)
target_include_directories(monitor_core PUBLIC include)
target_compile_options(monitor_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(system_observability_monitor src/main.cpp)
target_link_libraries(system_observability_monitor PRIVATE monitor_core)
target_compile_options(system_observability_monitor PRIVATE -Wall -Wextra -Wpedantic)

# Tests: built as monitor_tests and run with ctest (see tests/CMakeLists.txt).
enable_testing()
add_subdirectory(tests)
