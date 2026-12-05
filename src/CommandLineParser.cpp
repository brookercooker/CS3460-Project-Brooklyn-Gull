#include "CommandLineParser.hpp"

#include "SortStrategy.hpp"

#include <stdexcept>

std::string CommandLineParser::usage()
{
    return "Usage: system_observability_monitor [options]\n"
           "  -i, --interval <ms>     time between reports in milliseconds (default 1000)\n"
           "  -n, --top <N>           number of processes to show (default 10)\n"
           "  -s, --sort <cpu|memory> sort order (default cpu)\n"
           "  -c, --count <N>         stop after N reports (default 0 = run until Ctrl+C)\n"
           "  -h, --help              show this message\n";
}

long long CommandLineParser::parseNumber(const std::string& option, const std::string& text)
{
    try
    {
        std::size_t used = 0;
        const long long value = std::stoll(text, &used);
        if (used == text.size())
        {
            return value;
        }
    }
    catch (const std::exception&)
    {
        // stoll throws for text like "abc" or numbers that are too big.
        // Fall through to the clearer message below.
    }
    throw std::invalid_argument(option + " needs a whole number, got \"" + text + "\"");
}

namespace
{
    constexpr long long maxIntervalMs = 86'400'000; // one day
}

Config CommandLineParser::parse(int argc, const char* const argv[])
{
    Config config;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];

        if (arg == "-h" || arg == "--help")
        {
            config.showHelp = true;
            continue;
        }

        // Anything that isn't a known option is an error, even with no value after it.
        const bool known = arg == "-i" || arg == "--interval" || arg == "-n" || arg == "--top" ||
                           arg == "-s" || arg == "--sort" || arg == "-c" || arg == "--count";
        if (!known)
        {
            throw std::invalid_argument("unknown option " + arg);
        }

        // Every known option needs a value after it.
        if (i + 1 >= argc)
        {
            throw std::invalid_argument("missing value after " + arg);
        }
        const std::string value = argv[++i];

        if (arg == "-i" || arg == "--interval")
        {
            const long long ms = parseNumber(arg, value);
            if (ms <= 0)
            {
                throw std::invalid_argument(arg + " must be greater than 0");
            }
            if (ms > maxIntervalMs)
            {
                throw std::invalid_argument(arg + " can't be more than " + std::to_string(maxIntervalMs) +
                                            " (one day)");
            }
            config.interval = std::chrono::milliseconds(ms);
        }
        else if (arg == "-n" || arg == "--top")
        {
            const long long top = parseNumber(arg, value);
            if (top <= 0)
            {
                throw std::invalid_argument(arg + " must be greater than 0");
            }
            config.topN = static_cast<std::size_t>(top);
        }
        else if (arg == "-s" || arg == "--sort")
        {
            // makeSortStrategy() is the single place sort names are checked,
            // so ask it here instead of repeating the list of valid names.
            // It throws std::invalid_argument for an unknown name.
            (void)makeSortStrategy(value);
            config.sortName = value;
        }
        else if (arg == "-c" || arg == "--count")
        {
            config.count = parseNumber(arg, value);
            if (config.count < 0)
            {
                throw std::invalid_argument(arg + " can't be negative");
            }
        }
        else
        {
            throw std::invalid_argument("unknown option " + arg);
        }
    }

    return config;
}
