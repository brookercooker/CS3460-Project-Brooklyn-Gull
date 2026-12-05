#pragma once

#include "Config.hpp"

#include <string>

// Turns the program arguments into a Config.
class CommandLineParser
{
  public:
    // Throws std::invalid_argument with a readable message for bad input:
    // unknown options, missing values, non-numbers, or out-of-range values.
    [[nodiscard]] static Config parse(int argc, const char* const argv[]);

    // The --help text.
    [[nodiscard]] static std::string usage();

  private:
    // Converts an option's value to a whole number, or throws.
    [[nodiscard]] static long long parseNumber(const std::string& option, const std::string& text);
};
