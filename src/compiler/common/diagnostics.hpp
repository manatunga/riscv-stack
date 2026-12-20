/// @file diagnostics.hpp
/// @brief Error, warning, and note reporting structures for the compiler pipeline.

#pragma once

#include <cstdint>
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "source_file.hpp"

namespace noralite::compiler
{
    /// @brief Severity level of a compiler diagnostic.
    enum class ErrorSeverity : std::uint8_t
    {
        ERROR = 0, ///< Fatal issue preventing valid code generation.
        WARNING,   ///< Non-fatal suspicious construct.
        NOTE       ///< Supplemental context attached to another diagnostic.
    };

    /// @brief Converts an ErrorSeverity enum into a lowercase display label.
    /// @param severity The severity level to convert.
    /// @return Human-readable string view ("error", "warning", or "note").
    [[nodiscard]] constexpr std::string_view severity_to_string(ErrorSeverity severity) noexcept
    {
        switch (severity)
        {
        case ErrorSeverity::ERROR:
            return "error";
        case ErrorSeverity::WARNING:
            return "warning";
        case ErrorSeverity::NOTE:
            return "note";
        default:
            return "error";
        }
    }

    /// @brief Categorized diagnostic codes grouped by compiler stage.
    enum class ErrorCode : std::uint8_t
    {
        LEX_INVALID_CHAR = 0,     ///< Unrecognized character in input stream.
        LEX_INVALID_NUMBER,       ///< Malformed integer, hex, or binary literal.
        LEX_UNTERMINATED_STRING,  ///< String literal missing closing double quote.
        LEX_UNTERMINATED_CHAR,    ///< Character literal missing closing single quote or invalid length.
        LEX_UNTERMINATED_COMMENT, ///< Block comment reached end of file before closing delimiter.
        LEX_INVALID_ESCAPE,       ///< Unknown escape sequence in string or character literal.

        PARSE_UNEXPECTED_TOKEN = 20, ///< Token violated expected grammar rule.
        PARSE_EXPECTED_EXPRESSION,   ///< Missing expression where an operand was required.
        PARSE_EXPECTED_TYPE,         ///< Missing or invalid type annotation.
        PARSE_EXPECTED_SEMICOLON,    ///< Statement missing terminating semicolon.
        PARSE_UNCLOSED_DELIMITER,    ///< Unmatched opening parenthesis, brace, or bracket.
        PARSE_INVALID_ASSIGN_TARGET, ///< Left-hand side of assignment is not assignable.

        SEMA_UNDEFINED_SYMBOL = 40, ///< Referenced identifier not found in any visible scope.
        SEMA_DUPLICATE_SYMBOL,      ///< Identifier declared more than once in the same scope.
        SEMA_UNKNOWN_TYPE,          ///< Referenced type name does not exist.
        SEMA_TYPE_MISMATCH,         ///< Incompatible types in expression, assignment, or return.
        SEMA_IMMUTABLE_ASSIGNMENT,  ///< Attempted write to an immutable constant or binding.
        SEMA_INVALID_ARG_COUNT,     ///< Function or intrinsic called with wrong argument count.
        SEMA_INVALID_FIELD_ACCESS,  ///< Member access on invalid type or unknown field name.
        SEMA_INVALID_INDEX_ACCESS,  ///< Subscript indexing applied to non-array/non-slice type.
        SEMA_UNSAFE_REQUIRED,       ///< Inline assembly or privileged op used outside unsafe block.
        SEMA_INVALID_CONTROL_FLOW,  ///< Break or continue used outside an enclosing loop.
        SEMA_MISSING_RETURN,        ///< Non-void function missing return statement on a control path.
        SEMA_CONST_EVAL_FAILED,     ///< Expression could not be evaluated at compile time.

        CODEGEN_IMM_OUT_OF_RANGE = 70, ///< Immediate operand exceeds RV32I bitfield range.
        CODEGEN_REGISTER_EXHAUSTED,    ///< Expression exceeded available RV32I registers.
        CODEGEN_UNSUPPORTED_OP,        ///< Construct not supported by RV32I code generator.

        WARN_UNUSED_VARIABLE = 90, ///< Declared variable is never read.
        WARN_UNREACHABLE_CODE,     ///< Statement cannot be reached after control-flow exit.
        WARN_IMPLICIT_TRUNCATION   ///< Value implicitly narrowed to a smaller integer width.
    };

    /// @brief Converts an ErrorCode enum into its uppercase identifier string.
    /// @param code The diagnostic error code to convert.
    /// @return Human-readable string view of the enum name (or "UNKNOWN_ERROR").
    [[nodiscard]] constexpr std::string_view code_to_string(ErrorCode code) noexcept
    {
        switch (code)
        {
        case ErrorCode::LEX_INVALID_CHAR:
            return "LEX_INVALID_CHAR";
        case ErrorCode::LEX_INVALID_NUMBER:
            return "LEX_INVALID_NUMBER";
        case ErrorCode::LEX_UNTERMINATED_STRING:
            return "LEX_UNTERMINATED_STRING";
        case ErrorCode::LEX_UNTERMINATED_CHAR:
            return "LEX_UNTERMINATED_CHAR";
        case ErrorCode::LEX_UNTERMINATED_COMMENT:
            return "LEX_UNTERMINATED_COMMENT";
        case ErrorCode::LEX_INVALID_ESCAPE:
            return "LEX_INVALID_ESCAPE";
        case ErrorCode::PARSE_UNEXPECTED_TOKEN:
            return "PARSE_UNEXPECTED_TOKEN";
        case ErrorCode::PARSE_EXPECTED_EXPRESSION:
            return "PARSE_EXPECTED_EXPRESSION";
        case ErrorCode::PARSE_EXPECTED_TYPE:
            return "PARSE_EXPECTED_TYPE";
        case ErrorCode::PARSE_EXPECTED_SEMICOLON:
            return "PARSE_EXPECTED_SEMICOLON";
        case ErrorCode::PARSE_UNCLOSED_DELIMITER:
            return "PARSE_UNCLOSED_DELIMITER";
        case ErrorCode::PARSE_INVALID_ASSIGN_TARGET:
            return "PARSE_INVALID_ASSIGN_TARGET";
        case ErrorCode::SEMA_UNDEFINED_SYMBOL:
            return "SEMA_UNDEFINED_SYMBOL";
        case ErrorCode::SEMA_DUPLICATE_SYMBOL:
            return "SEMA_DUPLICATE_SYMBOL";
        case ErrorCode::SEMA_UNKNOWN_TYPE:
            return "SEMA_UNKNOWN_TYPE";
        case ErrorCode::SEMA_TYPE_MISMATCH:
            return "SEMA_TYPE_MISMATCH";
        case ErrorCode::SEMA_IMMUTABLE_ASSIGNMENT:
            return "SEMA_IMMUTABLE_ASSIGNMENT";
        case ErrorCode::SEMA_INVALID_ARG_COUNT:
            return "SEMA_INVALID_ARG_COUNT";
        case ErrorCode::SEMA_INVALID_FIELD_ACCESS:
            return "SEMA_INVALID_FIELD_ACCESS";
        case ErrorCode::SEMA_INVALID_INDEX_ACCESS:
            return "SEMA_INVALID_INDEX_ACCESS";
        case ErrorCode::SEMA_UNSAFE_REQUIRED:
            return "SEMA_UNSAFE_REQUIRED";
        case ErrorCode::SEMA_INVALID_CONTROL_FLOW:
            return "SEMA_INVALID_CONTROL_FLOW";
        case ErrorCode::SEMA_MISSING_RETURN:
            return "SEMA_MISSING_RETURN";
        case ErrorCode::SEMA_CONST_EVAL_FAILED:
            return "SEMA_CONST_EVAL_FAILED";
        case ErrorCode::CODEGEN_IMM_OUT_OF_RANGE:
            return "CODEGEN_IMM_OUT_OF_RANGE";
        case ErrorCode::CODEGEN_REGISTER_EXHAUSTED:
            return "CODEGEN_REGISTER_EXHAUSTED";
        case ErrorCode::CODEGEN_UNSUPPORTED_OP:
            return "CODEGEN_UNSUPPORTED_OP";
        case ErrorCode::WARN_UNUSED_VARIABLE:
            return "WARN_UNUSED_VARIABLE";
        case ErrorCode::WARN_UNREACHABLE_CODE:
            return "WARN_UNREACHABLE_CODE";
        case ErrorCode::WARN_IMPLICIT_TRUNCATION:
            return "WARN_IMPLICIT_TRUNCATION";
        default:
            return "UNKNOWN_ERROR";
        }
    }

    /// @brief Represents a single diagnostic message tied to a source location.
    struct Diagnostic
    {
        ErrorSeverity severity = ErrorSeverity::ERROR;  ///< Diagnostic severity level.
        ErrorCode code = ErrorCode::LEX_INVALID_CHAR;   ///< Stage-specific error category.
        Location location{};                            ///< Source coordinate of the issue.
        std::string message = "";                       ///< Primary diagnostic description.
        std::optional<std::string> hint = std::nullopt; ///< Optional fix suggestion.
    };

    /// @brief Collects and formats diagnostics across all compiler stages.
    class Diagnostics
    {
    public:
        /// @brief Records a new diagnostic and updates the error state if severe.
        /// @param diagnostic The diagnostic entry to store.
        void report(Diagnostic diagnostic);

        /// @brief Checks whether at least one ERROR-level diagnostic was recorded.
        /// @return True if any error occurred, false otherwise.
        [[nodiscard]] bool has_error() const noexcept;

        /// @brief Returns read-only access to all recorded diagnostics.
        /// @return Constant reference to the internal diagnostic list.
        [[nodiscard]] const std::vector<Diagnostic> &entries() const noexcept;

        /// @brief Formats and writes all recorded diagnostics with source line context.
        /// @param source_file Source file providing filename and offending line text.
        /// @param out Output stream to write formatted diagnostics to.
        void render(const SourceFile &source_file, std::ostream &out = std::cerr) const;

    private:
        std::vector<Diagnostic> diagnostics_{}; ///< Accumulated diagnostic entries.
        bool has_errors_ = false;               ///< Cached flag indicating any ERROR entry.
    };

} // namespace noralite::compiler

namespace std
{
    template <>

    /// @brief Specialization of std::formatter for noralite::compiler::ErrorCode.
    struct formatter<noralite::compiler::ErrorCode> : formatter<std::string_view>
    {
        template <typename FormatContext>

        /// @brief Formats an ErrorCode value as its string representation.
        /// @tparam FormatContext Output formatting context type.
        /// @param code The error code to format.
        /// @param ctx The formatting context receiving the output.
        /// @return Iterator pointing past the formatted output.
        auto format(noralite::compiler::ErrorCode code, FormatContext &ctx) const
        {
            std::string_view code_str = noralite::compiler::code_to_string(code);
            return formatter<std::string_view>::format(code_str, ctx);
        }
    };
} // namespace std
