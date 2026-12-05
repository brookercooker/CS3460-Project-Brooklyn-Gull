// Runs the tests. Usage:
//   monitor_tests          run every test
//   monitor_tests T5       run one test (this is how ctest calls it)
//   monitor_tests --list   list the test IDs and names

#include "TestHarness.hpp"

#include <exception>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char* argv[])
{
    std::vector<test::TestCase> tests;
    test::addCollectorTests(tests);
    test::addMetricsTests(tests);
    test::addSortingTests(tests);
    test::addCommandLineTests(tests);
    test::addReporterTests(tests);
    test::addAppTests(tests);

    const std::string only = argc > 1 ? argv[1] : "";

    if (only == "--list")
    {
        for (const auto& t : tests)
        {
            std::cout << t.id << "  " << t.name << '\n';
        }
        return 0;
    }

    int ran = 0;
    int failed = 0;
    for (const auto& t : tests)
    {
        if (!only.empty() && t.id != only)
        {
            continue;
        }

        ++ran;
        test::g_failures = 0;
        try
        {
            t.run();
        }
        catch (const std::exception& e)
        {
            std::cout << "    unexpected exception: " << e.what() << '\n';
            ++test::g_failures;
        }

        const bool passed = test::g_failures == 0;
        std::cout << (passed ? "[PASS] " : "[FAIL] ") << t.id << " - " << t.name << '\n';
        if (!passed)
        {
            ++failed;
        }
    }

    if (ran == 0)
    {
        std::cout << "No test named \"" << only << "\". Use --list to see them.\n";
        return 1;
    }

    std::cout << '\n' << (ran - failed) << " of " << ran << " tests passed\n";
    return failed == 0 ? 0 : 1;
}
