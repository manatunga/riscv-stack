/// @file token.hpp
/// @brief Token definitions, punctuation/keyword mappings, and formatting helpers for the lexer.

#pragma once

#include <array>
#include <cstdint>
#include <format>
#include <string_view>
#include <utility>

namespace noralite::compiler
{
    /// @brief Categorizes every lexical token produced by the NORAlang scanner.
    enum class TokenKind : std::uint8_t
    {
        Invalid = 0,   ///< Unrecognized or malformed lexical token.
        EoF,           ///< End-of-file sentinel token.
        Identifier,    ///< User-defined identifier or built-in type name.
        IntLiteral,    ///< Decimal, hexadecimal, or binary integer literal.
        StringLiteral, ///< Double-quoted string literal.
        CharLiteral,   ///< Single-quoted character literal.

        Func,     ///< 'func' function declaration keyword.
        Let,      ///< 'let' mutable variable binding keyword.
        Const,    ///< 'const' compile-time immutable binding keyword.
        Static,   ///< 'static' global storage declaration keyword.
        Extern,   ///< 'extern' external symbol linkage keyword.
        Struct,   ///< 'struct' composite data type keyword.
        Enum,     ///< 'enum' enumerated type keyword.
        Type,     ///< 'type' type alias keyword.
        If,       ///< 'if' conditional branch keyword.
        Else,     ///< 'else' fallback branch keyword.
        While,    ///< 'while' pre-condition loop keyword.
        Until,    ///< 'until' negated pre-condition loop keyword.
        For,      ///< 'for' slice/range iteration keyword.
        In,       ///< 'in' iteration target separator keyword.
        Loop,     ///< 'loop' unconditional infinite loop keyword.
        Match,    ///< 'match' pattern-matching keyword.
        Break,    ///< 'break' loop exit keyword.
        Continue, ///< 'continue' loop iteration skip keyword.
        Return,   ///< 'return' function return keyword.
        True,     ///< 'true' boolean literal keyword.
        False,    ///< 'false' boolean literal keyword.
        Null,     ///< 'null' zero-address literal keyword.
        As,       ///< 'as' explicit type cast operator keyword.
        Sizeof,   ///< 'sizeof' compile-time byte size operator keyword.
        Unsafe,   ///< 'unsafe' privileged/inline-assembly block keyword.
        Asm,      ///< 'asm' inline RV32I assembly block keyword.

        LParen,    ///< '(' left parenthesis.
        RParen,    ///< ')' right parenthesis.
        LBrace,    ///< '{' left curly brace.
        RBrace,    ///< '}' right curly brace.
        LBracket,  ///< '[' left square bracket.
        RBracket,  ///< ']' right square bracket.
        Semicolon, ///< ';' statement terminator.
        Colon,     ///< ':' type annotation or return type separator.
        Comma,     ///< ',' argument or element separator.
        Dot,       ///< '.' member or intrinsic access operator.

        Plus,          ///< '+' addition operator.
        Minus,         ///< '-' subtraction or unary negation operator.
        Star,          ///< '*' multiplication operator.
        Slash,         ///< '/' division operator.
        Percent,       ///< '%' remainder operator.
        PlusPlus,      ///< '++' increment operator.
        MinusMinus,    ///< '--' decrement operator.
        Ampersand,     ///< '&' bitwise AND operator.
        Pipe,          ///< '|' bitwise OR operator.
        Caret,         ///< '^' bitwise XOR operator.
        Tilde,         ///< '~' bitwise NOT operator.
        BangAmpersand, ///< '!&' bitwise clear (AND-NOT) operator.
        ShiftLeft,     ///< '<<' bitwise left shift operator.
        ShiftRight,    ///< '>>' bitwise right shift operator.
        EqualEqual,    ///< '==' equality comparison operator.
        BangEqual,     ///< '!=' inequality comparison operator.
        Less,          ///< '<' less-than comparison operator.
        LessEqual,     ///< '<=' less-than-or-equal comparison operator.
        Greater,       ///< '>' greater-than comparison operator.
        GreaterEqual,  ///< '>=' greater-than-or-equal comparison operator.
        Bang,          ///< '!' logical NOT operator.
        AndAnd,        ///< '&&' logical AND operator.
        OrOr,          ///< '||' logical OR operator.
        Assign,        ///< '=' assignment operator.
        PlusEqual,     ///< '+=' addition assignment operator.
        MinusEqual,    ///< '-=' subtraction assignment operator.
        StarEqual,     ///< '*=' multiplication assignment operator.
        SlashEqual,    ///< '/=' division assignment operator.
        OrEqual,       ///< '|=' bitwise OR assignment operator.
        AndEqual       ///< '&=' bitwise AND assignment operator.
    };

    /// @brief Converts a TokenKind enum into its PascalCase identifier string.
    /// @param kind The token kind to convert.
    /// @return Human-readable string view of the enum name (or "Unknown").
    [[nodiscard]] constexpr std::string_view kind_to_string(TokenKind kind) noexcept
    {
        switch (kind)
        {
        case TokenKind::Invalid:
            return "Invalid";
        case TokenKind::EoF:
            return "EoF";
        case TokenKind::Identifier:
            return "Identifier";
        case TokenKind::IntLiteral:
            return "IntLiteral";
        case TokenKind::StringLiteral:
            return "StringLiteral";
        case TokenKind::CharLiteral:
            return "CharLiteral";
        case TokenKind::Func:
            return "Func";
        case TokenKind::Let:
            return "Let";
        case TokenKind::Const:
            return "Const";
        case TokenKind::Static:
            return "Static";
        case TokenKind::Extern:
            return "Extern";
        case TokenKind::Struct:
            return "Struct";
        case TokenKind::Enum:
            return "Enum";
        case TokenKind::Type:
            return "Type";
        case TokenKind::If:
            return "If";
        case TokenKind::Else:
            return "Else";
        case TokenKind::While:
            return "While";
        case TokenKind::Until:
            return "Until";
        case TokenKind::For:
            return "For";
        case TokenKind::In:
            return "In";
        case TokenKind::Loop:
            return "Loop";
        case TokenKind::Match:
            return "Match";
        case TokenKind::Break:
            return "Break";
        case TokenKind::Continue:
            return "Continue";
        case TokenKind::Return:
            return "Return";
        case TokenKind::True:
            return "True";
        case TokenKind::False:
            return "False";
        case TokenKind::Null:
            return "Null";
        case TokenKind::As:
            return "As";
        case TokenKind::Sizeof:
            return "Sizeof";
        case TokenKind::Unsafe:
            return "Unsafe";
        case TokenKind::Asm:
            return "Asm";
        case TokenKind::LParen:
            return "LParen";
        case TokenKind::RParen:
            return "RParen";
        case TokenKind::LBrace:
            return "LBrace";
        case TokenKind::RBrace:
            return "RBrace";
        case TokenKind::LBracket:
            return "LBracket";
        case TokenKind::RBracket:
            return "RBracket";
        case TokenKind::Semicolon:
            return "Semicolon";
        case TokenKind::Colon:
            return "Colon";
        case TokenKind::Comma:
            return "Comma";
        case TokenKind::Dot:
            return "Dot";
        case TokenKind::Plus:
            return "Plus";
        case TokenKind::Minus:
            return "Minus";
        case TokenKind::Star:
            return "Star";
        case TokenKind::Slash:
            return "Slash";
        case TokenKind::Percent:
            return "Percent";
        case TokenKind::PlusPlus:
            return "PlusPlus";
        case TokenKind::MinusMinus:
            return "MinusMinus";
        case TokenKind::Ampersand:
            return "Ampersand";
        case TokenKind::Pipe:
            return "Pipe";
        case TokenKind::Caret:
            return "Caret";
        case TokenKind::Tilde:
            return "Tilde";
        case TokenKind::BangAmpersand:
            return "BangAmpersand";
        case TokenKind::ShiftLeft:
            return "ShiftLeft";
        case TokenKind::ShiftRight:
            return "ShiftRight";
        case TokenKind::EqualEqual:
            return "EqualEqual";
        case TokenKind::BangEqual:
            return "BangEqual";
        case TokenKind::Less:
            return "Less";
        case TokenKind::LessEqual:
            return "LessEqual";
        case TokenKind::Greater:
            return "Greater";
        case TokenKind::GreaterEqual:
            return "GreaterEqual";
        case TokenKind::Bang:
            return "Bang";
        case TokenKind::AndAnd:
            return "AndAnd";
        case TokenKind::OrOr:
            return "OrOr";
        case TokenKind::Assign:
            return "Assign";
        case TokenKind::PlusEqual:
            return "PlusEqual";
        case TokenKind::MinusEqual:
            return "MinusEqual";
        case TokenKind::StarEqual:
            return "StarEqual";
        case TokenKind::SlashEqual:
            return "SlashEqual";
        case TokenKind::OrEqual:
            return "OrEqual";
        case TokenKind::AndEqual:
            return "AndEqual";
        default:
            return "Unknown";
        }
    }

    /// @brief Converts a punctuation or operator TokenKind into its source symbol text.
    /// @param kind The punctuation or operator token kind.
    /// @return Literal symbol string view (or "Unknown" for non-punctuation tokens).
    [[nodiscard]] constexpr std::string_view kind_to_punc(TokenKind kind) noexcept
    {
        switch (kind)
        {
        case TokenKind::LParen:
            return "(";
        case TokenKind::RParen:
            return ")";
        case TokenKind::LBrace:
            return "{";
        case TokenKind::RBrace:
            return "}";
        case TokenKind::LBracket:
            return "[";
        case TokenKind::RBracket:
            return "]";
        case TokenKind::Semicolon:
            return ";";
        case TokenKind::Colon:
            return ":";
        case TokenKind::Comma:
            return ",";
        case TokenKind::Dot:
            return ".";
        case TokenKind::Plus:
            return "+";
        case TokenKind::Minus:
            return "-";
        case TokenKind::Star:
            return "*";
        case TokenKind::Slash:
            return "/";
        case TokenKind::Percent:
            return "%";
        case TokenKind::PlusPlus:
            return "++";
        case TokenKind::MinusMinus:
            return "--";
        case TokenKind::Ampersand:
            return "&";
        case TokenKind::Pipe:
            return "|";
        case TokenKind::Caret:
            return "^";
        case TokenKind::Tilde:
            return "~";
        case TokenKind::BangAmpersand:
            return "!&";
        case TokenKind::ShiftLeft:
            return "<<";
        case TokenKind::ShiftRight:
            return ">>";
        case TokenKind::EqualEqual:
            return "==";
        case TokenKind::BangEqual:
            return "!=";
        case TokenKind::Less:
            return "<";
        case TokenKind::LessEqual:
            return "<=";
        case TokenKind::Greater:
            return ">";
        case TokenKind::GreaterEqual:
            return ">=";
        case TokenKind::Bang:
            return "!";
        case TokenKind::AndAnd:
            return "&&";
        case TokenKind::OrOr:
            return "||";
        case TokenKind::Assign:
            return "=";
        case TokenKind::PlusEqual:
            return "+=";
        case TokenKind::MinusEqual:
            return "-=";
        case TokenKind::StarEqual:
            return "*=";
        case TokenKind::SlashEqual:
            return "/=";
        case TokenKind::OrEqual:
            return "|=";
        case TokenKind::AndEqual:
            return "&=";
        default:
            return "Unknown";
        }
    }

    /// @brief Resolves an identifier slice to a reserved keyword TokenKind if matched.
    /// @param text Source text slice of the scanned identifier.
    /// @return Matching keyword TokenKind, or TokenKind::Identifier if not a keyword.
    [[nodiscard]] constexpr TokenKind lookup_keyword(std::string_view text) noexcept
    {
        constexpr std::array<std::pair<std::string_view, TokenKind>, 26> keywords = {{
            {"func", TokenKind::Func},
            {"let", TokenKind::Let},
            {"const", TokenKind::Const},
            {"static", TokenKind::Static},
            {"extern", TokenKind::Extern},
            {"struct", TokenKind::Struct},
            {"enum", TokenKind::Enum},
            {"type", TokenKind::Type},
            {"if", TokenKind::If},
            {"else", TokenKind::Else},
            {"while", TokenKind::While},
            {"until", TokenKind::Until},
            {"for", TokenKind::For},
            {"in", TokenKind::In},
            {"loop", TokenKind::Loop},
            {"match", TokenKind::Match},
            {"break", TokenKind::Break},
            {"continue", TokenKind::Continue},
            {"return", TokenKind::Return},
            {"true", TokenKind::True},
            {"false", TokenKind::False},
            {"null", TokenKind::Null},
            {"as", TokenKind::As},
            {"sizeof", TokenKind::Sizeof},
            {"unsafe", TokenKind::Unsafe},
            {"asm", TokenKind::Asm},
        }};

        for (const auto &[keyword, kind] : keywords)
        {
            if (text == keyword)
            {
                return kind;
            }
        }

        return TokenKind::Identifier;
    }

    /// @brief Represents a lightweight lexical token via half-open byte offsets [start, end).
    struct Token
    {
        std::uint32_t start = 0;             ///< Starting byte offset in the source buffer (inclusive).
        std::uint32_t end = 0;               ///< Ending byte offset in the source buffer (exclusive).
        TokenKind kind = TokenKind::Invalid; ///< Lexical category of this token.
    };

} // namespace noralite::compiler

namespace std
{
    template <>

    /// @brief Specialization of std::formatter for noralite::compiler::TokenKind.
    struct formatter<noralite::compiler::TokenKind> : formatter<std::string_view>
    {
        template <typename FormatContext>

        /// @brief Formats a TokenKind value as its string representation.
        /// @tparam FormatContext Output formatting context type.
        /// @param kind The token kind to format.
        /// @param ctx The formatting context receiving the output.
        /// @return Iterator pointing past the formatted output.
        auto format(noralite::compiler::TokenKind kind, FormatContext &ctx) const
        {
            std::string_view kind_str = noralite::compiler::kind_to_string(kind);
            return formatter<std::string_view>::format(kind_str, ctx);
        }
    };
} // namespace std
