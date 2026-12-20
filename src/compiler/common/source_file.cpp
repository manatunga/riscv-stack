/// @file source_file.cpp
/// @brief Implementation of SourceFile zero-copy slicing and line/column resolution.

#include <algorithm>
#include <utility>

#include "source_file.hpp"

namespace noralite::compiler
{
    SourceFile::SourceFile(std::string filename, std::string source) noexcept
        : filename_(std::move(filename)), source_(std::move(source)) {}

    std::string_view SourceFile::content() const noexcept
    {
        return source_;
    }

    std::string_view SourceFile::filename() const noexcept
    {
        return filename_;
    }

    std::string_view SourceFile::extract_source(std::uint32_t start, std::uint32_t end) const noexcept
    {
        return content().substr(start, end - start);
    }

    Location SourceFile::calculate_location(std::uint32_t start, std::uint32_t end) const noexcept
    {
        std::uint32_t row = 1;
        std::uint32_t col = 1;
        const std::size_t clamped_start = std::min<std::size_t>(start, source_.size());

        for (std::size_t current = 0; current < clamped_start; ++current)
        {
            if (source_[current] == '\n')
            {
                row++;
                col = 1;
            }
            else
            {
                col++;
            }
        }

        const std::uint32_t length = (end > start) ? (end - start) : 1;

        return Location{.row = row, .col = col, .length = length};
    }

    std::string_view SourceFile::get_line(std::uint32_t row) const noexcept
    {
        if (row == 0)
        {
            return {};
        }

        std::size_t line = 1;
        std::size_t current = 0;
        std::size_t line_start = 0;

        while (current < source_.size())
        {
            if (line == row)
            {
                line_start = current;
                break;
            }
            if (source_[current] == '\n')
            {
                line++;
            }

            current++;
        }

        if (line != row)
        {
            return {};
        }

        while (current < source_.size() && source_[current] != '\n')
        {
            current++;
        }

        if (current > line_start && source_[current - 1] == '\r')
        {
            current--;
        }

        return content().substr(line_start, current - line_start);
    }

} // namespace noralite::compiler
