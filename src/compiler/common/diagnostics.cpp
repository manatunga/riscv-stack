/// @file diagnostics.cpp
/// @brief Implementation of Diagnostics error collection and source rendering.

#include <algorithm>
#include <ostream>
#include <utility>

#include "diagnostics.hpp"

namespace noralite::compiler
{
    void Diagnostics::report(Diagnostic diagnostic)
    {
        if (diagnostic.severity == ErrorSeverity::ERROR)
        {
            has_errors_ = true;
        }
        diagnostics_.push_back(std::move(diagnostic));
    }

    bool Diagnostics::has_errors() const noexcept
    {
        return has_errors_;
    }

    const std::vector<Diagnostic> &Diagnostics::entries() const noexcept
    {
        return diagnostics_;
    }

    void Diagnostics::render(const SourceFile &source_file, std::ostream &out) const
    {
        for (const auto &diagnostic : diagnostics_)
        {
            out << severity_to_string(diagnostic.severity) << ": " << diagnostic.message << "\n";
            out << "  --> " << source_file.filename() << ":" << diagnostic.location.row << ":" << diagnostic.location.col << "\n";

            const std::string gutter(std::to_string(diagnostic.location.row).size(), ' ');
            const std::string_view line = source_file.get_line(diagnostic.location.row);

            const std::size_t raw_pad = (diagnostic.location.col > 0) ? (diagnostic.location.col - 1) : 0;
            const std::size_t pad = std::min<std::size_t>(raw_pad, line.size());
            const std::string spaces_before_caret(pad, ' ');
            const std::string carets(std::max<std::uint32_t>(1, diagnostic.location.length), '^');

            out << gutter << " |\n";
            out << diagnostic.location.row << " | " << line << "\n";
            out << gutter << " | " << spaces_before_caret << carets << "\n";

            if (diagnostic.hint.has_value())
            {
                out << gutter << " = help: " << *diagnostic.hint << "\n";
            }
        }
    }

} // namespace noralite::compiler
