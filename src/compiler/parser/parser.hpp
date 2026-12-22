/// @file parser.hpp
/// @brief Recursive-descent statement parser and Pratt expression parser for NORAlang.

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "../common/diagnostics.hpp"
#include "../common/source_file.hpp"
#include "../lexer/lexer.hpp"
#include "../lexer/token.hpp"
#include "ast.hpp"

namespace noralite::compiler
{
    /// @brief Parses a token stream from Lexer into a flat-arena AST inside AstArena.
    class Parser
    {
    public:
        /// @brief Constructs a Parser and primes its two-token lookahead window.
        /// @param lexer Streaming lexical scanner supplying tokens.
        /// @param arena Flat AST arena receiving allocated nodes and child index lists.
        /// @param diagnostics Diagnostic sink for reporting syntax errors.
        /// @param source_file Source file providing byte-to-location resolution.
        Parser(
            Lexer &lexer,
            AstArena &arena,
            Diagnostics &diagnostics,
            const SourceFile &source_file);

        /// @brief Parses all top-level declarations in the source file until end-of-file.
        void parse_program();

    private:
        /// @brief Checks whether the current lookahead token is TokenKind::EoF.
        /// @return True if no more tokens remain, false otherwise.
        [[nodiscard]] bool is_at_end() const noexcept;

        /// @brief Returns the current unconsumed token without advancing.
        /// @return Constant reference to the current Token.
        [[nodiscard]] const Token &peek() const noexcept;

        /// @brief Returns one token ahead of the current token without advancing.
        /// @return Constant reference to the next lookahead Token.
        [[nodiscard]] const Token &peek_next() const noexcept;

        /// @brief Checks whether the current token matches the expected kind.
        /// @param kind TokenKind to test against.
        /// @return True if peek().kind == kind, false otherwise.
        [[nodiscard]] bool check(TokenKind kind) const noexcept;

        /// @brief Consumes the current token, shifts the lookahead window, and returns the consumed token.
        /// @return Token that was current prior to advancing.
        Token advance();

        /// @brief Consumes the current token if it matches the given kind.
        /// @param kind TokenKind to match and consume.
        /// @return True if matched and consumed, false otherwise.
        bool match(TokenKind kind);

        /// @brief Consumes the current token if it matches kind, or reports a diagnostic error.
        /// @param kind Expected TokenKind.
        /// @param code Diagnostic ErrorCode to report on mismatch.
        /// @param message Primary error description.
        /// @param hint Optional fix suggestion.
        /// @return True if matched, false if an error was reported.
        bool expect(
            TokenKind kind,
            ErrorCode code,
            std::string_view expected,
            std::string_view hint);

        /// @brief Advances tokens until a statement boundary (';', '}') or top-level keyword for error recovery.
        void skip_to_next_line();

        /// @brief Parses a named type or array/slice type annotation.
        /// @return NodeIndex of the allocated TypeNamed or TypeArray node.
        [[nodiscard]] NodeIndex parse_type();

        /// @brief Dispatches and parses a single statement or declaration.
        /// @return NodeIndex of the allocated statement/declaration node (or INVALID_NODE on error).
        [[nodiscard]] NodeIndex parse_statement();

        /// @brief Parses a brace-delimited block of statements ('{ ... }').
        /// @return NodeIndex of the allocated BlockStmt node.
        [[nodiscard]] NodeIndex parse_block();

        /// @brief Parses a mutable local variable binding ('let name: Type = expr;').
        /// @return NodeIndex of the allocated LetStmt node.
        [[nodiscard]] NodeIndex parse_let_statement();

        /// @brief Parses a compile-time constant declaration ('const NAME: Type = expr;').
        /// @return NodeIndex of the allocated ConstStmt node.
        [[nodiscard]] NodeIndex parse_const_statement();

        /// @brief Parses a global mutable storage declaration ('static name: Type = expr;').
        /// @return NodeIndex of the allocated StaticStmt node.
        [[nodiscard]] NodeIndex parse_static_statement();

        /// @brief Parses an external symbol declaration ('extern name: Type;').
        /// @return NodeIndex of the allocated ExternStmt node.
        [[nodiscard]] NodeIndex parse_extern_statement();

        /// @brief Parses a function declaration ('func name(params): ReturnType { ... }').
        /// @return NodeIndex of the allocated FuncDecl node.
        [[nodiscard]] NodeIndex parse_function_decl(
            bool is_extern = false,
            std::optional<std::uint32_t> start = std::nullopt);

        /// @brief Parses a composite structure declaration ('struct Name { ... }').
        /// @return NodeIndex of the allocated StructDecl node.
        [[nodiscard]] NodeIndex parse_struct_decl();

        /// @brief Parses an enumerated type declaration ('enum Name { ... }').
        /// @return NodeIndex of the allocated EnumDecl node.
        [[nodiscard]] NodeIndex parse_enum_decl();

        /// @brief Parses a conditional branch ('if cond { ... } else { ... }').
        /// @return NodeIndex of the allocated IfStmt node.
        [[nodiscard]] NodeIndex parse_if_statement();

        /// @brief Parses a pre-condition loop ('while cond { ... }').
        /// @return NodeIndex of the allocated WhileStmt node.
        [[nodiscard]] NodeIndex parse_while_statement();

        /// @brief Parses a negated pre-condition loop ('until cond { ... }').
        /// @return NodeIndex of the allocated UntilStmt node.
        [[nodiscard]] NodeIndex parse_until_statement();

        /// @brief Parses an iteration loop ('for item in iter { ... }').
        /// @return NodeIndex of the allocated ForStmt node.
        [[nodiscard]] NodeIndex parse_for_statement();

        /// @brief Parses an unconditional infinite loop ('loop { ... }').
        /// @return NodeIndex of the allocated LoopStmt node.
        [[nodiscard]] NodeIndex parse_loop_statement();

        /// @brief Parses a function return statement ('return expr;' or 'return;').
        /// @return NodeIndex of the allocated ReturnStmt node.
        [[nodiscard]] NodeIndex parse_return_statement();

        /// @brief Parses a privileged low-level block ('unsafe { ... }').
        /// @return NodeIndex of the allocated UnsafeStmt node.
        [[nodiscard]] NodeIndex parse_unsafe_statement();

        /// @brief Parses an inline RV32I assembly block ('asm { ... }').
        /// @return NodeIndex of the allocated AsmStmt node.
        [[nodiscard]] NodeIndex parse_asm_statement();

        /// @brief Parses an expression using Pratt operator-precedence climbing.
        /// @param min_binding_power Minimum infix binding power required to continue climbing.
        /// @return NodeIndex of the root expression node.
        [[nodiscard]] NodeIndex parse_expression(int min_binding_power = 0);

        /// @brief Parses postfix operations (calls '()', indexing '[]', field access '.', '++', '--').
        /// @param lhs Left-hand primary or prefix expression NodeIndex.
        /// @return NodeIndex after applying all chained postfix operations.
        [[nodiscard]] NodeIndex parse_postfix(NodeIndex lhs);

        Lexer &lexer_;                  ///< Streaming lexer supplying tokens.
        AstArena &arena_;               ///< Flat AST storage receiving allocated nodes.
        Diagnostics &diagnostics_;      ///< Diagnostic sink for syntax errors.
        const SourceFile &source_file_; ///< Source file used for location lookup.
        Token current_{};               ///< Current unconsumed lookahead token.
        Token peek_{};                  ///< Next lookahead token (one past current_).
    };

} // namespace noralite::compiler
