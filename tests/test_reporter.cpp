// T15: report formatting, captured in a string instead of std::cout.

#include "TestHarness.hpp"

#include "Reporter.hpp"

#include <sstream>

namespace
{
    using test::check;
    using namespace std::chrono_literals;

    bool contains(const std::string& text, const std::string& part)
    {
        return text.find(part) != std::string::npos;
    }

    void reportFormatting() // T15
    {
        // A normal report: 5 processes collected, 2 shown.
        SystemSnapshot snapshot;
        snapshot.cpu_usage = 18.44;
        snapshot.memory = { 16000000, 6000000, 10000000 };
        snapshot.processes.resize(5);

        ProcessInfo shown;
        shown.pid = 4210;
        shown.name = "worker";
        shown.cpu_usage = 82.14;
        shown.memory_kb = 219136;
        const std::vector<ProcessInfo> rows = { shown, shown };

        std::ostringstream out;
        Reporter(out).print(snapshot, rows, "CPU", 1000ms);
        const std::string text = out.str();
        std::cout << text;
        check(contains(text, "CPU: 18.4%"), "summary shows CPU: 18.4%");
        check(contains(text, "total=16000000 used=10000000 available=6000000"), "summary shows memory");
        check(contains(text, "Processes collected: 5 | Showing: 2 | Sort: CPU | Interval: 1000 ms"),
              "summary shows counts, sort and interval");
        check(contains(text, "82.1"), "process CPU shows one decimal place");

        // Unavailable values and a long name.
        SystemSnapshot empty;
        ProcessInfo unknown;
        unknown.pid = 2;
        unknown.name = "a_very_long_process_name_30chr";
        std::ostringstream out2;
        Reporter(out2).print(empty, { unknown }, "CPU", 1000ms);
        const std::string text2 = out2.str();
        std::cout << text2;
        check(contains(text2, "CPU: --"), "unavailable overall CPU prints as --");
        check(contains(text2, "a_very_long_pro "), "name is cut to 15 characters");
        check(!contains(text2, "a_very_long_proc"), "nothing past 15 characters is printed");
        check(contains(text2, "      --          --"), "unavailable CPU and memory print as --, not 0");

        // The StreamStateGuard puts the stream's formatting back afterward.
        std::ostringstream out3;
        const auto flagsBefore = out3.flags();
        Reporter(out3).print(snapshot, rows, "CPU", 1000ms);
        check(out3.flags() == flagsBefore, "stream formatting is restored after printing");
    }
} // namespace

void test::addReporterTests(std::vector<TestCase>& tests)
{
    tests.push_back({ "T15", "Report formatting (R9)", reportFormatting });
}
