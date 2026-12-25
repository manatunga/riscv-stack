/// @file analyzer.hpp
/// @brief Two-pass semantic analyzer performing name resolution, type checking, and control-flow validation.

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "../common/diagnostics.hpp"
#include "../common/source_file.hpp"
#include "../parser/ast.hpp"
#include "symbol_table.hpp"
#include "types.hpp"

namespace noralite::compiler
{
    /// @brief Orchestrates two-pass semantic analysis over an AstArena and stores resolved semantic side-tables.
    class Analyzer
    {
    public:
        /// @brief Constructs the semantic analyzer and pre-sizes AST semantic side-tables.
        /// @param arena Immutable flat-arena AST produced by the parser.
        /// @param source_file Backing source file for slicing identifier and literal text.
        /// @param diagnostics Diagnostic sink for reporting semantic errors and warnings.
        explicit Analyzer(
            const AstArena &arena,
            const SourceFile &source_file,
            Diagnostics &diagnostics);

        /// @brief Executes Pass 1 (top-level collection) and Pass 2 (body resolution and type checking).
        /// @return True if semantic analysis completed with zero errors; false otherwise.
        [[nodiscard]] bool analyze();

        /// @brief Returns read-only access to the canonical TypeTable populated during analysis.
        [[nodiscard]] const TypeTable &types() const noexcept;

        /// @brief Returns read-only access to the permanent SymbolTable populated during analysis.
        [[nodiscard]] const SymbolTable &symbols() const noexcept;

        /// @brief Retrieves the resolved SymbolId associated with the given AST node index.
        /// @param index NodeIndex into AstArena.
        /// @return Resolved SymbolId, or INVALID_SYMBOL if none applies or index is out of bounds.
        [[nodiscard]] SymbolId node_symbol(NodeIndex index) const noexcept;

        /// @brief Retrieves the resolved TypeId associated with the given AST node index.
        /// @param index NodeIndex into AstArena.
        /// @return Resolved TypeId, or INVALID_TYPE if untyped or index is out of bounds.
        [[nodiscard]] TypeId node_type(NodeIndex index) const noexcept;

    private:
        /// @brief Pass 1: Collects and registers all top-level functions, constants, statics, and externs.
        void collect_top_level();

        /// @brief Pass 2: Validates global initializers and analyzes all function bodies.
        void analyze_top_level_bodies();

        /// @brief Resolves a syntactic AST type node (TypeNamed, TypeArray) into a canonical TypeId.
        /// @param type_node NodeIndex of the type expression in AstArena.
        /// @return Canonical TypeId, or INVALID_TYPE on error.
        [[nodiscard]] TypeId resolve_type_node(NodeIndex type_node);

        /// @brief Resolves names and validates semantics for a statement AST node.
        /// @param stmt_node NodeIndex of the statement in AstArena.
        void analyze_stmt(NodeIndex stmt_node);

        /// @brief Resolves names and infers/checks the TypeId of an expression AST node.
        /// @param expr_node NodeIndex of the expression in AstArena.
        /// @param expected_type Optional contextual TypeId used for literal type adoption.
        /// @return Resolved TypeId of the expression, or INVALID_TYPE on error.
        [[nodiscard]] TypeId analyze_expr(NodeIndex expr_node, TypeId expected_type = INVALID_TYPE);

        /// @brief Determines whether an expression designates an addressable memory location (L-value).
        /// @param expr_node NodeIndex of the target expression.
        /// @return True if the expression can appear on the left-hand side of an assignment.
        [[nodiscard]] bool check_lvalue(NodeIndex expr_node) const noexcept;

        /// @brief Checks whether a statement guarantees a return along every control-flow path.
        /// @param stmt_node NodeIndex of the statement or block to inspect.
        /// @return True if all execution paths terminate in a return statement.
        [[nodiscard]] bool stmt_always_returns(NodeIndex stmt_node) const noexcept;

        /// @brief Evaluates a compile-time constant expression into an unsigned 32-bit integer.
        /// @param expr_node NodeIndex of the constant expression (e.g., IntLiteral or Const identifier).
        /// @return Evaluated uint32_t value on success, or std::nullopt if non-constant or invalid.
        [[nodiscard]] std::optional<std::uint32_t> evaluate_const_uint(NodeIndex expr_node);

        const AstArena &arena_;
        const SourceFile &source_file_;
        Diagnostics &diagnostics_;

        TypeTable types_{};
        SymbolTable symbols_{};
        std::vector<SymbolId> node_symbols_{};
        std::vector<TypeId> node_types_{};

        TypeId current_return_type_ = INVALID_TYPE;
        std::uint32_t loop_depth_ = 0;
        std::uint32_t unsafe_depth_ = 0;
    };
} // namespace noralite::compiler
