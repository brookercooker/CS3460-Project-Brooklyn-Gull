#include "CommandLineParser.hpp"
#include "MonitorApp.hpp"
#include "SnapshotCollector.hpp"

#include <exception>
#include <iostream>

int main(int argc, char* argv[])
{
    try
    {
        const Config config = CommandLineParser::parse(argc, argv);
        if (config.showHelp)
        {
            std::cout << CommandLineParser::usage();
            return 0;
        }

        MonitorApp app(config, SnapshotCollector{}, std::cout);
        app.run();
    }
    catch (const std::exception& e)
    {
        // Bad options, unreadable /proc files, etc. all end up here.
        std::cerr << "system_observability_monitor: " << e.what() << '\n';
        std::cerr << "Run with --help to see the options.\n";
        return 1;
    }
    return 0;
}
