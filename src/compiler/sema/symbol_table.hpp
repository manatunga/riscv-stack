/// @file symbol_table.hpp
/// @brief Lexical scope tree, permanent symbol arena, and O(1) active lookup table for NoraLang.

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "types.hpp"

namespace noralite::compiler
{
    /// @brief Unique index identifying a lexical scope inside SymbolTable.
    using ScopeId = std::uint32_t;

    /// @brief Sentinel ScopeId representing the absence of a parent or valid scope.
    constexpr ScopeId INVALID_SCOPE = UINT32_MAX;

    /// @brief Fixed ScopeId assigned to the outermost file/global scope.
    constexpr ScopeId GLOBAL_SCOPE = 0;

    /// @brief Unique index identifying a declared symbol entry inside SymbolTable.
    using SymbolId = std::uint32_t;

    /// @brief Sentinel SymbolId representing an unresolved or invalid symbol.
    constexpr SymbolId INVALID_SYMBOL = 0;

    /// @brief Classification of named entities stored in the symbol table.
    enum class SymbolKind : std::uint8_t
    {
        Invalid = 0,
        Var,
        Const,
        Param,
        Func
    };

    /// @brief Flat descriptor representing a single lexical scope in the scope tree.
    struct Scope
    {
        ScopeId parent = INVALID_SCOPE; ///< Enclosing ScopeId, or INVALID_SCOPE for GLOBAL_SCOPE.
        std::uint32_t decl_start = 0;   ///< Starting index in decl_stack_ when this scope was entered.
    };

    /// @brief Permanent descriptor for a declared variable, constant, parameter, or function.
    struct Symbol
    {
        std::string_view name = "";                              ///< Zero-copy identifier slice into SourceFile.
        ScopeId scope = INVALID_SCOPE;                           ///< Lexical ScopeId where this symbol was declared.
        TypeId type = INVALID_TYPE;                              ///< Value TypeId, or return TypeId for functions.
        std::uint32_t param_start = 0;                           ///< Starting index in param_types_ for function parameters
        std::optional<std::uint32_t> const_value = std::nullopt; ///< Optional storage of numeric contant value.
        SymbolId prev_in_bucket = INVALID_SYMBOL;                ///< Intrusive link to the next older symbol in the same hash bucket.
        std::uint16_t param_count = 0;                           ///< Number of parameters when kind is SymbolKind::Func.
        SymbolKind kind = SymbolKind::Invalid;                   ///< Semantic category of this symbol.
    };

    /// @brief Data-oriented symbol table supporting O(1) lexical lookup and scope-exit unlinking.
    class SymbolTable
    {
    public:
        /// @brief Constructs the symbol table with a power-of-two hash bucket array and global scope.
        /// @param bucket_count Number of hash buckets for active name lookup (defaults to 256).
        explicit SymbolTable(std::size_t bucket_count = 256);

        /// @brief Opens a new child lexical scope nested under the current scope.
        /// @return Newly allocated ScopeId.
        [[nodiscard]] ScopeId enter_scope();

        /// @brief Closes the current scope and unlinks all symbols declared within it from active lookup.
        void exit_scope() noexcept;

        /// @brief Returns the currently active ScopeId.
        [[nodiscard]] ScopeId current_scope() const noexcept;

        /// @brief Declares a new symbol in the current scope if no duplicate name exists in that scope.
        /// @param symbol Symbol metadata to register (scope and bucket links are populated automatically).
        /// @return Assigned SymbolId on success, or std::nullopt if redeclared in the current scope.
        [[nodiscard]] std::optional<SymbolId> declare(const Symbol &symbol);

        /// @brief Resolves an identifier name to its innermost visible SymbolId across active scopes.
        /// @param name Identifier string slice to look up.
        /// @return Matching SymbolId, or INVALID_SYMBOL if undeclared in all enclosing scopes.
        [[nodiscard]] SymbolId lookup(std::string_view name) const noexcept;

        /// @brief Resolves an identifier name strictly within the current active scope.
        /// @param name Identifier string slice to look up.
        /// @return Matching SymbolId in current_scope_, or INVALID_SYMBOL if not declared there.
        [[nodiscard]] SymbolId lookup_in_current_scope(std::string_view name) const noexcept;

        /// @brief Appends a contiguous list of parameter TypeIds to the parameter pool.
        /// @param params Ordered parameter types for a function declaration.
        /// @return Starting index inside param_types_ to store in Symbol::param_start.
        [[nodiscard]] std::uint32_t add_param_types(std::span<const TypeId> params);

        /// @brief Returns a zero-copy view of a function symbol's parameter TypeIds.
        /// @param func_id SymbolId of a SymbolKind::Func entry.
        /// @return Contiguous span of parameter TypeIds.
        [[nodiscard]] std::span<const TypeId> get_param_types(SymbolId func_id) const noexcept;

        /// @brief Retrieves the permanent Symbol descriptor for a valid SymbolId.
        /// @param id SymbolId index into symbols_.
        /// @return Const reference to the corresponding Symbol entry (falls back to Invalid on out-of-bounds).
        [[nodiscard]] const Symbol &get_symbol(SymbolId id) const noexcept;

        /// @brief Retrieves the Scope descriptor for a valid ScopeId.
        /// @param id ScopeId index into scopes_.
        /// @return Const reference to the corresponding Scope entry.
        [[nodiscard]] const Scope &get_scope(ScopeId id) const noexcept;

    private:
        std::vector<Scope> scopes_{};
        std::vector<Symbol> symbols_{};
        std::vector<TypeId> param_types_{};
        std::vector<SymbolId> buckets_{};
        std::vector<SymbolId> decl_stack_{};
        ScopeId current_scope_ = GLOBAL_SCOPE;
    };
} // namespace noralite::compiler
