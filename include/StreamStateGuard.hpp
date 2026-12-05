#pragma once

#include <ios>
#include <ostream>

// RAII guard for an output stream's formatting. The constructor saves the
// stream's flags, fill character and precision; the destructor puts them
// back. Reporter uses it so settings like std::left or std::setprecision
// don't leak into std::cout after a report, even if printing throws.
class StreamStateGuard
{
  public:
    explicit StreamStateGuard(std::ostream& out) :
        m_out(out),
        m_flags(out.flags()),
        m_fill(out.fill()),
        m_precision(out.precision())
    {
    }

    ~StreamStateGuard()
    {
        m_out.flags(m_flags);
        m_out.fill(m_fill);
        m_out.precision(m_precision);
    }

    // Copying a guard would restore the same stream twice, so forbid it.
    StreamStateGuard(const StreamStateGuard&) = delete;
    StreamStateGuard& operator=(const StreamStateGuard&) = delete;

  private:
    std::ostream& m_out;
    std::ios_base::fmtflags m_flags;
    char m_fill;
    std::streamsize m_precision;
};
