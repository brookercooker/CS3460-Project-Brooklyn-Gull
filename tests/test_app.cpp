// T17: the whole refresh loop on fixture data.

#include "TestHarness.hpp"

#include "MonitorApp.hpp"

#include <sstream>
#include <stdexcept>

namespace
{
    using test::check;
    using namespace std::chrono_literals;

    int countOf(const std::string& text, const std::string& part)
    {
        int count = 0;
        for (auto pos = text.find(part); pos != std::string::npos; pos = text.find(part, pos + 1))
        {
            ++count;
        }
        return count;
    }

    void endToEnd() // T17
    {
        Config config;
        config.interval = 10ms;
        config.count = 2;

        std::ostringstream out;
        MonitorApp app(config, SnapshotCollector(test::fixture("proc_basic")), out);
        app.run();
        const std::string text = out.str();
        std::cout << text;

        check(text.rfind("Collecting baseline sample", 0) == 0, "starts with the baseline message");
        check(countOf(text, "===== Report") == 2, "exactly 2 reports");
        check(countOf(text, "Processes collected: 2 | Showing: 2 | Sort: CPU | Interval: 10 ms") == 2,
              "each report has the full summary line");
        check(countOf(text, "total=16000000 used=10000000 available=6000000") == 2, "memory from meminfo");
        check(countOf(text, "bash") == 2 && countOf(text, "init") == 2, "both processes in every table");
    }

    void outputFailure() // T18
    {
        Config config;
        config.interval = 10ms;
        config.count = 3;

        std::ostringstream out;
        out.setstate(std::ios::badbit); // behaves like a closed or full output
        MonitorApp app(config, SnapshotCollector(test::fixture("proc_basic")), out);
        test::checkThrows<std::runtime_error>([&] { app.run(); }, "a failed output stream is reported");
    }
} // namespace

void test::addAppTests(std::vector<TestCase>& tests)
{
    tests.push_back({ "T17", "End-to-end (R1-R9)", endToEnd });
    tests.push_back({ "T18", "Output write failure (R10)", outputFailure });
}
