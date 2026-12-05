#pragma once

#include "ProcessInfo.hpp"
#include "SortStrategy.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// Picks the rows to display. Uses whatever SortStrategy it's given without
// knowing which sort order it is (the "context" in the Strategy pattern).
class ProcessSorter
{
  public:
    // Takes ownership of the strategy. Throws std::invalid_argument if it's null.
    explicit ProcessSorter(std::unique_ptr<SortStrategy> strategy);

    // Returns a sorted copy holding at most topN processes. The input is
    // taken by const reference, so the full list can never be changed here.
    [[nodiscard]] std::vector<ProcessInfo> selectRows(const std::vector<ProcessInfo>& processes,
                                                      std::size_t topN) const;

    // The current strategy's label, e.g. "CPU".
    [[nodiscard]] std::string label() const;

  private:
    std::unique_ptr<SortStrategy> m_strategy;
};
