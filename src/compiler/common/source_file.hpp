/// @file source_file.hpp
/// @brief Owns source text buffers and provides zero-copy slicing and line/column lookup.

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace noralite::compiler
{
    /// @brief Represents a 1-indexed source position and span length for diagnostics.
    struct Location
    {
        std::uint32_t row = 1;    ///< 1-indexed line number.
        std::uint32_t col = 1;    ///< 1-indexed column offset within the line.
        std::uint32_t length = 1; ///< Character span length for caret rendering.
    };

    /// @brief Owns the raw source buffer for a compilation unit and resolves byte offsets.
    class SourceFile
    {
    public:
        /// @brief Constructs a SourceFile from a filename and raw source text.
        /// @param filename Path or display name of the source file.
        /// @param source Full source code contents.
        SourceFile(std::string filename, std::string source) noexcept;

        /// @brief Returns a non-owning view of the entire source buffer.
        /// @return String view covering the full source contents.
        [[nodiscard]] std::string_view content() const noexcept;

        /// @brief Returns the filename associated with this source buffer.
        /// @return String view of the filename.
        [[nodiscard]] std::string_view filename() const noexcept;

        /// @brief Slices a half-open byte range [start, end) from the source buffer.
        /// @param start Starting byte offset (inclusive).
        /// @param end Ending byte offset (exclusive).
        /// @return String view of the requested source slice.
        [[nodiscard]] std::string_view extract_source(std::uint32_t start, std::uint32_t end) const noexcept;

        /// @brief Computes 1-indexed row, column, and span length from byte offsets.
        /// @param start Starting byte offset (inclusive).
        /// @param end Ending byte offset (exclusive).
        /// @return Resolved Location struct.
        [[nodiscard]] Location calculate_location(std::uint32_t start, std::uint32_t end) const noexcept;

        /// @brief Extracts the full text of a specific 1-indexed line (excluding newline characters).
        /// @param row 1-indexed line number to retrieve.
        /// @return String view of the requested line, or empty if out of bounds.
        [[nodiscard]] std::string_view get_line(std::uint32_t row) const noexcept;

    private:
        std::string filename_; ///< Path or display name of the source file.
        std::string source_;   ///< Owned buffer containing the full source text.
    };

} // namespace noralite::compiler
