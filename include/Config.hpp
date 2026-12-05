#pragma once

#include <chrono>
#include <cstddef>
#include <string>

// Program settings from the command line, with their defaults.
struct Config
{
    std::chrono::milliseconds interval{ 1000 }; // time between reports
    std::size_t topN = 10;                      // how many process rows to show
    std::string sortName = "cpu";               // passed to makeSortStrategy()
    long long count = 0;                        // number of reports; 0 = run until Ctrl+C
    bool showHelp = false;
};
