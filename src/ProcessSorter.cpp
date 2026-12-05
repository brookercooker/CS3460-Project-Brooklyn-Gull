#include "ProcessSorter.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

ProcessSorter::ProcessSorter(std::unique_ptr<SortStrategy> strategy) :
    m_strategy(std::move(strategy))
{
    if (!m_strategy)
    {
        throw std::invalid_argument("ProcessSorter needs a sort strategy");
    }
}

std::vector<ProcessInfo> ProcessSorter::selectRows(const std::vector<ProcessInfo>& processes,
                                                   std::size_t topN) const
{
    std::vector<ProcessInfo> rows = processes; // copy: the input is never changed

    // The lambda hands each comparison to the strategy. ProcessSorter
    // doesn't know or care which sort order it's using.
    std::sort(rows.begin(), rows.end(),
              [this](const ProcessInfo& a, const ProcessInfo& b) { return m_strategy->compare(a, b); });

    // Sort first, then keep the top N.
    if (rows.size() > topN)
    {
        rows.resize(topN);
    }
    return rows;
}

std::string ProcessSorter::label() const
{
    return m_strategy->label();
}
