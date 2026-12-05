// T13-T14: command-line options.

#include "TestHarness.hpp"

#include "CommandLineParser.hpp"

#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
    using test::check;
    using namespace std::chrono_literals;

    // Calls the parser the way main() would, with "prog" as argv[0].
    Config parse(std::vector<const char*> args)
    {
        args.insert(args.begin(), "prog");
        return CommandLineParser::parse(static_cast<int>(args.size()), args.data());
    }

    void validOptions() // T13
    {
        const Config defaults = parse({});
        check(defaults.interval == 1000ms, "default interval is 1000 ms");
        check(defaults.topN == 10, "default top is 10");
        check(defaults.sortName == "cpu", "default sort is cpu");
        check(defaults.count == 0, "default count is 0 (run forever)");

        const Config all = parse({ "-i", "2000", "-n", "5", "-s", "memory", "-c", "3" });
        check(all.interval == 2000ms, "interval 2000 ms");
        check(all.topN == 5, "top 5");
        check(all.sortName == "memory", "sort memory");
        check(all.count == 3, "count 3");

        check(parse({ "--help" }).showHelp, "--help sets showHelp");
    }

    void invalidOptions() // T14
    {
        struct BadInput
        {
            std::vector<const char*> args;
            std::string messagePart; // the error message has to mention this
        };
        const std::vector<BadInput> badInputs = {
            { { "-i", "0" }, "greater than 0" },
            { { "-n", "abc" }, "whole number" },
            { { "-c", "-1" }, "negative" },
            { { "-i" }, "missing value after -i" },
            { { "--bogus", "1" }, "unknown option --bogus" },
            { { "--bogus" }, "unknown option --bogus" },   // unknown option as the last argument
            { { "-x" }, "unknown option -x" },
            { { "--interval=500" }, "unknown option --interval=500" },
            { { "-i", "99999999999" }, "one day" },
            { { "--sort", "size" }, "--sort must be" }
        };
        for (const auto& bad : badInputs)
        {
            std::string shown;
            for (const char* a : bad.args)
            {
                shown += std::string(a) + " ";
            }
            std::string message;
            try
            {
                (void)parse(bad.args);
            }
            catch (const std::invalid_argument& e)
            {
                message = e.what();
                std::cout << "    threw as expected: " << message << '\n';
            }
            check(!message.empty(), shown + "is rejected");
            check(message.find(bad.messagePart) != std::string::npos,
                  shown + "message mentions \"" + bad.messagePart + "\"");
        }
    }
} // namespace

void test::addCommandLineTests(std::vector<TestCase>& tests)
{
    tests.push_back({ "T13", "Valid options (R8)", validOptions });
    tests.push_back({ "T14", "Invalid options (R8)", invalidOptions });
}
