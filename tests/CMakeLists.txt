# Test program: plain C++ with a small harness (TestHarness.hpp), no
# external framework. Each test is also registered with CTest on its own,
# so `ctest` shows a pass/fail line per test ID.

add_executable(monitor_tests
    test_main.cpp
    test_app.cpp
    test_cli.cpp
    test_collectors.cpp
    test_metrics.cpp
    test_reporter.cpp
    test_sorting.cpp
)
target_link_libraries(monitor_tests PRIVATE monitor_core)
target_compile_options(monitor_tests PRIVATE -Wall -Wextra -Wpedantic)

# Where the fake /proc folders live.
target_compile_definitions(monitor_tests PRIVATE
    FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

foreach(n RANGE 1 18)
    add_test(NAME T${n} COMMAND monitor_tests T${n})
endforeach()
