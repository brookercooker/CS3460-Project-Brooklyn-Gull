#pragma once

// A tiny test harness using only the standard library. Each test is a
// function; check() records a failed expectation, and the runner in
// test_main.cpp prints PASS or FAIL for every test.

#include <exception>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace test
{
    // Failed checks in the test that's currently running.
    inline int g_failures = 0;

    struct TestCase
    {
        std::string id;   // e.g. "T1", used by ctest
        std::string name; // e.g. "Memory summary (R1)"
        std::function<void()> run;
    };

    inline void check(bool condition, const std::string& what)
    {
        if (!condition)
        {
            std::cout << "    check failed: " << what << '\n';
            ++g_failures;
        }
    }

    // Passes only if calling f throws exactly the Expected exception type.
    template <typename Expected, typename Func>
    void checkThrows(Func f, const std::string& what)
    {
        try
        {
            f();
        }
        catch (const Expected& e)
        {
            std::cout << "    threw as expected: " << e.what() << '\n';
            return;
        }
        catch (const std::exception& e)
        {
            check(false, what + " (threw a different exception: " + e.what() + ")");
            return;
        }
        check(false, what + " (nothing was thrown)");
    }

    // Full path to a fake /proc folder in tests/fixtures/.
    inline std::string fixture(const std::string& name)
    {
        return std::string(FIXTURES_DIR) + "/" + name;
    }

    // Each test file adds its tests to the list.
    void addCollectorTests(std::vector<TestCase>& tests);
    void addMetricsTests(std::vector<TestCase>& tests);
    void addSortingTests(std::vector<TestCase>& tests);
    void addCommandLineTests(std::vector<TestCase>& tests);
    void addReporterTests(std::vector<TestCase>& tests);
    void addAppTests(std::vector<TestCase>& tests);
} // namespace test
