/// @file lexer.hpp
/// @brief Streaming zero-copy lexical scanner for NORAlang source files.

#pragma once

#include <cstdint>
#include <string_view>

#include "../common/diagnostics.hpp"
#include "../common/source_file.hpp"
#include "token.hpp"

namespace noralite::compiler
{
    /// @brief Pull-based streaming scanner that produces tokens on demand from a SourceFile.
    class Lexer
    {
    public:
        /// @brief Constructs a streaming Lexer bound to a source file and diagnostic sink.
        /// @param source_file Source file providing text content and location resolution.
        /// @param diagnostics Diagnostic collector for lexical errors.
        Lexer(const SourceFile &source_file, Diagnostics &diagnostics) noexcept;

        /// @brief Scans and returns the next lexical token from the input stream.
        /// @return Next Token in the stream, or TokenKind::EoF once exhausted.
        [[nodiscard]] Token next_token();

    private:
        /// @brief Returns a non-owning view of the underlying source text.
        /// @return String view covering the full source contents.
        [[nodiscard]] std::string_view content() const noexcept;

        /// @brief Checks whether the scanning cursor has reached the end of the source buffer.
        /// @return True if current_ >= content().size(), false otherwise.
        [[nodiscard]] bool is_at_end() const noexcept;

        /// @brief Returns the current unconsumed character without advancing.
        /// @return Current character, or '\0' if at end of file.
        [[nodiscard]] char peek() const noexcept;

        /// @brief Returns one character ahead of the current cursor without advancing.
        /// @return Next character, or '\0' if past end of file.
        [[nodiscard]] char peek_next() const noexcept;

        /// @brief Consumes and returns the current character, advancing current_ by one byte.
        /// @return The consumed character.
        char advance() noexcept;

        /// @brief Skips spaces, tabs, carriage returns, and newlines.
        void skip_whitespace() noexcept;

        /// @brief Skips single-line (//) and multi-line (/* ... */) comments.
        void skip_comment() noexcept;

        /// @brief Scans an identifier or reserved keyword starting at start_.
        /// @return Token with TokenKind::Identifier or a matched keyword kind.
        [[nodiscard]] Token scan_identifier() noexcept;

        /// @brief Scans a decimal, hexadecimal (0x), or binary (0b) integer literal.
        /// @return Token with TokenKind::IntLiteral or TokenKind::Invalid on malformed radix.
        [[nodiscard]] Token scan_number();

        /// @brief Scans a double-quoted string literal and validates escape sequences.
        /// @return Token with TokenKind::StringLiteral or TokenKind::Invalid if unterminated.
        [[nodiscard]] Token scan_string();

        /// @brief Scans a single-quoted character literal and validates its length/escape.
        /// @return Token with TokenKind::CharLiteral or TokenKind::Invalid if malformed.
        [[nodiscard]] Token scan_char();

        const SourceFile &source_file_; ///< Source file providing text content and location resolution.
        Diagnostics &diagnostics_;      ///< Diagnostic sink for reporting lexical errors.
        std::uint32_t start_ = 0;       ///< Starting byte offset of the token currently being scanned.
        std::uint32_t current_ = 0;     ///< Current scanning cursor offset in the source buffer.
    };

} // namespace noralite::compiler
