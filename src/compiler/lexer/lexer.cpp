/// @file lexer.cpp
/// @brief Implementation of the streaming zero-copy lexical scanner for NORAlang.

#include <algorithm>
#include <array>
#include <format>

#include "lexer.hpp"

namespace noralite::compiler
{
    namespace
    {
        /// @brief Checks whether a character can start or continue an identifier.
        /// @param c Character to inspect.
        /// @return True for ASCII letters ('a'-'z', 'A'-'Z') or underscore ('_').
        constexpr bool is_alpha(char c) noexcept
        {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c == '_');
        }

        /// @brief Checks whether a character is an ASCII decimal digit.
        /// @param c Character to inspect.
        /// @return True for '0'-'9'.
        constexpr bool is_digit(char c) noexcept
        {
            return (c >= '0' && c <= '9');
        }

        /// @brief Checks whether a character is alphanumeric or an underscore.
        /// @param c Character to inspect.
        /// @return True if is_alpha(c) or is_digit(c).
        constexpr bool is_alnum(char c) noexcept
        {
            return is_alpha(c) || is_digit(c);
        }

        /// @brief Checks whether a character is a valid hexadecimal digit.
        /// @param c Character to inspect.
        /// @return True for '0'-'9', 'a'-'f', or 'A'-'F'.
        constexpr bool is_hex_digit(char c) noexcept
        {
            return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        }

        /// @brief Checks whether a character is a valid binary digit.
        /// @param c Character to inspect.
        /// @return True for '0' or '1'.
        constexpr bool is_bin_digit(char c) noexcept
        {
            return (c == '0' || c == '1');
        }

        /// @brief Checks whether a character is a supported escape code after a backslash.
        /// @param c Escaped character following '\\'.
        /// @return True if c is one of n, r, t, \\, ', ", or 0.
        constexpr bool is_valid_escape(char c) noexcept
        {
            constexpr std::array<char, 7> valid_escapes{'n', 'r', 't', '\\', '\'', '"', '0'};
            return std::ranges::find(valid_escapes, c) != valid_escapes.end();
        }
    } // namespace

    Lexer::Lexer(const SourceFile &source_file, Diagnostics &diagnostics) noexcept
        : source_file_(source_file), diagnostics_(diagnostics) {}

    std::string_view Lexer::content() const noexcept
    {
        return source_file_.content();
    }

    bool Lexer::is_at_end() const noexcept
    {
        return current_ >= content().size();
    }

    char Lexer::peek() const noexcept
    {
        return is_at_end() ? '\0' : content()[current_];
    }

    char Lexer::peek_next() const noexcept
    {
        return (current_ + 1 >= content().size()) ? '\0' : content()[current_ + 1];
    }

    char Lexer::advance() noexcept
    {
        const char c = peek();
        current_++;
        return c;
    }

    void Lexer::skip_whitespace() noexcept
    {
        while (!is_at_end() && (peek() == ' ' || peek() == '\n' || peek() == '\t' || peek() == '\r'))
        {
            advance();
        }
    }

    void Lexer::skip_comment() noexcept
    {
        while (!is_at_end() && peek() != '\n')
        {
            advance();
        }
    }

    Token Lexer::scan_identifier() noexcept
    {
        while (!is_at_end() && is_alnum(peek()))
        {
            advance();
        }

        const std::string_view lexeme = source_file_.extract_source(start_, current_);
        const TokenKind kind = lookup_keyword(lexeme);

        return Token{
            .start = start_,
            .end = current_,
            .kind = kind,
        };
    }

    Token Lexer::scan_number()
    {
        if (content()[start_] == '0' && (peek() == 'x' || peek() == 'X' || peek() == 'b' || peek() == 'B'))
        {
            const char prefix = advance();
            const bool is_hex = (prefix == 'x' || prefix == 'X');
            const auto is_valid_radix_digit = is_hex ? is_hex_digit : is_bin_digit;

            if (!is_valid_radix_digit(peek()))
            {
                while (!is_at_end() && is_alnum(peek()))
                {
                    advance();
                }

                const Location location = source_file_.calculate_location(start_, current_);
                const std::string_view valid_digits = is_hex ? "0-9, a-f" : "0 or 1";
                const std::string_view integer_type = is_hex ? "hexadecimal" : "binary";

                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::LEX_INVALID_NUMBER,
                    location,
                    std::format("expected digits after '0{}'", prefix),
                    std::format("provide {} digits ({}) after '0{}'", integer_type, valid_digits, prefix),
                });
                return Token{
                    .start = start_,
                    .end = current_,
                    .kind = TokenKind::Invalid,
                };
            }

            while (!is_at_end() && is_valid_radix_digit(peek()))
            {
                advance();
            }
        }
        else
        {
            while (!is_at_end() && is_digit(peek()))
            {
                advance();
            }
        }

        if (!is_at_end() && is_alnum(peek()))
        {
            while (!is_at_end() && is_alnum(peek()))
            {
                advance();
            }

            const Location location = source_file_.calculate_location(start_, current_);
            const std::string_view bad_lexeme = source_file_.extract_source(start_, current_);

            diagnostics_.report({
                ErrorSeverity::ERROR,
                ErrorCode::LEX_INVALID_NUMBER,
                location,
                std::format("invalid integer literal '{}'", bad_lexeme),
                "integer literals must use decimal (42), hex (0x2A), or binary (0b101010) digits",
            });
            return Token{
                .start = start_,
                .end = current_,
                .kind = TokenKind::Invalid,
            };
        }

        return Token{
            .start = start_,
            .end = current_,
            .kind = TokenKind::IntLiteral,
        };
    }

    Token Lexer::scan_string()
    {
        bool had_invalid_escape = false;

        while (peek() != '"')
        {
            if (is_at_end() || peek() == '\n')
            {
                const Location location = source_file_.calculate_location(start_, current_);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::LEX_UNTERMINATED_STRING,
                    location,
                    "unterminated string literal",
                    "close the string literal with '\"'",
                });
                return Token{
                    .start = start_,
                    .end = current_,
                    .kind = TokenKind::Invalid,
                };
            }

            if (peek() == '\\')
            {
                const std::uint32_t escape_start = current_;
                advance();

                if (is_at_end() || peek() == '\n')
                {
                    const Location location = source_file_.calculate_location(escape_start, current_);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::LEX_INVALID_ESCAPE,
                        location,
                        "invalid escape sequence",
                        "supported escapes are \\n, \\r, \\t, \\\\, \\', \\\", and \\0",
                    });
                    return Token{
                        .start = start_,
                        .end = current_,
                        .kind = TokenKind::Invalid,
                    };
                }

                if (!is_valid_escape(peek()))
                {
                    const Location location = source_file_.calculate_location(escape_start, current_ + 1);
                    const std::string_view sequence = source_file_.extract_source(escape_start, current_ + 1);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::LEX_INVALID_ESCAPE,
                        location,
                        std::format("unknown escape sequence '{}'", sequence),
                        "supported escapes are \\n, \\r, \\t, \\\\, \\', \\\", and \\0",
                    });
                    had_invalid_escape = true;
                }
            }

            advance();
        }

        advance();
        return Token{
            .start = start_,
            .end = current_,
            .kind = had_invalid_escape ? TokenKind::Invalid : TokenKind::StringLiteral,
        };
    }

    Token Lexer::scan_char()
    {
        if (is_at_end() || peek() == '\n')
        {
            const Location location = source_file_.calculate_location(start_, current_);
            diagnostics_.report({
                ErrorSeverity::ERROR,
                ErrorCode::LEX_UNTERMINATED_CHAR,
                location,
                "unterminated character literal",
                "close the character literal with '\''",
            });
            return Token{
                .start = start_,
                .end = current_,
                .kind = TokenKind::Invalid,
            };
        }

        if (peek() == '\'')
        {
            advance();
            const Location location = source_file_.calculate_location(start_, current_);
            diagnostics_.report({
                ErrorSeverity::ERROR,
                ErrorCode::LEX_UNTERMINATED_CHAR,
                location,
                "empty character literal",
                "character literals must contain a single character, e.g. 'a'",
            });
            return Token{
                .start = start_,
                .end = current_,
                .kind = TokenKind::Invalid,
            };
        }

        bool had_invalid_escape = false;

        if (peek() == '\\')
        {
            advance();
            if (is_at_end() || peek() == '\n')
            {
                const Location location = source_file_.calculate_location(start_, current_);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::LEX_INVALID_ESCAPE,
                    location,
                    "invalid escape sequence",
                    "supported escapes are \\n, \\r, \\t, \\\\, \\', \\\", and \\0",
                });
                return Token{
                    .start = start_,
                    .end = current_,
                    .kind = TokenKind::Invalid,
                };
            }

            if (!is_valid_escape(peek()))
            {
                const Location location = source_file_.calculate_location(start_, current_ + 1);
                const std::string_view sequence = source_file_.extract_source(start_, current_ + 1);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::LEX_INVALID_ESCAPE,
                    location,
                    std::format("unknown escape sequence '{}'", sequence),
                    "supported escapes are \\n, \\r, \\t, \\\\, \\', \\\", and \\0",
                });
                had_invalid_escape = true;
            }
        }

        advance();

        if (peek() != '\'')
        {
            while (!is_at_end() && peek() != '\n' && peek() != '\'')
            {
                advance();
            }

            if (peek() == '\'')
            {
                advance();
                const Location location = source_file_.calculate_location(start_, current_);
                const std::string_view bad_lexeme = source_file_.extract_source(start_, current_);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::LEX_UNTERMINATED_CHAR,
                    location,
                    std::format("character literal contains more than one character ({})", bad_lexeme),
                    "use double quotes (\"...\") for multi-character strings",
                });
            }
            else
            {
                const Location location = source_file_.calculate_location(start_, current_);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::LEX_UNTERMINATED_CHAR,
                    location,
                    "unterminated character literal",
                    "close the character literal with '\''",
                });
            }

            return Token{
                .start = start_,
                .end = current_,
                .kind = TokenKind::Invalid,
            };
        }

        advance();
        return Token{
            .start = start_,
            .end = current_,
            .kind = had_invalid_escape ? TokenKind::Invalid : TokenKind::CharLiteral,
        };
    }

    Token Lexer::next_token()
    {
        while (!is_at_end())
        {
            skip_whitespace();
            if (peek() == '/' && peek_next() == '/')
            {
                skip_comment();
            }
            else
            {
                break;
            }
        }

        if (is_at_end())
        {
            return Token{
                .start = current_,
                .end = current_,
                .kind = TokenKind::EoF,
            };
        }

        start_ = current_;
        const char c = advance();

        switch (c)
        {
        case '(':
            return Token{.start = start_, .end = current_, .kind = TokenKind::LParen};
        case ')':
            return Token{.start = start_, .end = current_, .kind = TokenKind::RParen};
        case '{':
            return Token{.start = start_, .end = current_, .kind = TokenKind::LBrace};
        case '}':
            return Token{.start = start_, .end = current_, .kind = TokenKind::RBrace};
        case '[':
            return Token{.start = start_, .end = current_, .kind = TokenKind::LBracket};
        case ']':
            return Token{.start = start_, .end = current_, .kind = TokenKind::RBracket};
        case ';':
            return Token{.start = start_, .end = current_, .kind = TokenKind::Semicolon};
        case ':':
            return Token{.start = start_, .end = current_, .kind = TokenKind::Colon};
        case ',':
            return Token{.start = start_, .end = current_, .kind = TokenKind::Comma};
        case '.':
            return Token{.start = start_, .end = current_, .kind = TokenKind::Dot};

        case '+':
            if (peek() == '+')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::PlusPlus};
            }
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::PlusEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Plus};

        case '-':
            if (peek() == '-')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::MinusMinus};
            }
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::MinusEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Minus};

        case '*':
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::StarEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Star};

        case '/':
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::SlashEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Slash};

        case '%':
            return Token{.start = start_, .end = current_, .kind = TokenKind::Percent};

        case '&':
            if (peek() == '&')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::AndAnd};
            }
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::AndEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Ampersand};

        case '|':
            if (peek() == '|')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::OrOr};
            }
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::OrEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Pipe};

        case '^':
            return Token{.start = start_, .end = current_, .kind = TokenKind::Caret};

        case '~':
            return Token{.start = start_, .end = current_, .kind = TokenKind::Tilde};

        case '!':
            if (peek() == '&')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::BangAmpersand};
            }
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::BangEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Bang};

        case '<':
            if (peek() == '<')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::ShiftLeft};
            }
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::LessEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Less};

        case '>':
            if (peek() == '>')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::ShiftRight};
            }
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::GreaterEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Greater};

        case '=':
            if (peek() == '=')
            {
                advance();
                return Token{.start = start_, .end = current_, .kind = TokenKind::EqualEqual};
            }
            return Token{.start = start_, .end = current_, .kind = TokenKind::Assign};

        case '"':
            return scan_string();

        case '\'':
            return scan_char();

        default:
            if (is_alpha(c))
            {
                return scan_identifier();
            }

            if (is_digit(c))
            {
                return scan_number();
            }

            const Location location = source_file_.calculate_location(start_, current_);
            diagnostics_.report({
                ErrorSeverity::ERROR,
                ErrorCode::LEX_INVALID_CHAR,
                location,
                std::format("unexpected character '{}'", c),
                "remove this character or check for a typo",
            });

            return Token{
                .start = start_,
                .end = current_,
                .kind = TokenKind::Invalid,
            };
        }
    }

} // namespace noralite::compiler
