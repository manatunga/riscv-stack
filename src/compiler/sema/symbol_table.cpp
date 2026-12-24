#include <functional>

#include "symbol_table.hpp"

namespace noralite::compiler
{
    namespace
    {
        /// @brief Computes a deterministic hash bucket index for an identifier name.
        /// @param name Identifier string slice to hash.
        /// @param bucket_count Total number of slots in the hash bucket array (must be > 0).
        /// @return Bucket index in the range [0, bucket_count - 1].
        [[nodiscard]] std::size_t hash_name(std::string_view name, std::size_t bucket_count) noexcept
        {
            return std::hash<std::string_view>{}(name) % bucket_count;
        }
    } // namespace

    SymbolTable::SymbolTable(std::size_t bucket_count)
        : buckets_(bucket_count, INVALID_SYMBOL), current_scope_(GLOBAL_SCOPE)
    {
        scopes_.push_back({
            .parent = INVALID_SCOPE,
        });
        symbols_.push_back(Symbol{});
    }

    ScopeId SymbolTable::enter_scope()
    {
        scopes_.push_back({
            .parent = current_scope(),
            .decl_start = static_cast<std::uint32_t>(decl_stack_.size()),
        });

        current_scope_ = static_cast<ScopeId>(scopes_.size() - 1);
        return current_scope();
    }

    void SymbolTable::exit_scope() noexcept
    {
        if (current_scope() == GLOBAL_SCOPE)
        {
            return;
        }

        while (decl_stack_.size() > scopes_[current_scope_].decl_start)
        {
            const SymbolId sym_id = decl_stack_.back();

            const std::size_t bucket_idx = hash_name(symbols_[sym_id].name, buckets_.size());
            buckets_[bucket_idx] = symbols_[sym_id].prev_in_bucket;

            decl_stack_.pop_back();
        }

        current_scope_ = scopes_[current_scope_].parent;
    }

    ScopeId SymbolTable::current_scope() const noexcept
    {
        return current_scope_;
    }

    std::optional<SymbolId> SymbolTable::declare(const Symbol &symbol)
    {
        const std::size_t bucket_idx = hash_name(symbol.name, buckets_.size());

        SymbolId curr = buckets_[bucket_idx];
        while (curr != INVALID_SYMBOL)
        {
            if (symbols_[curr].name == symbol.name && symbols_[curr].scope == current_scope())
            {
                return std::nullopt;
            }
            curr = symbols_[curr].prev_in_bucket;
        }

        symbols_.push_back(symbol);
        const SymbolId new_id = static_cast<SymbolId>(symbols_.size() - 1);

        symbols_[new_id].scope = current_scope();
        symbols_[new_id].prev_in_bucket = buckets_[bucket_idx];

        buckets_[bucket_idx] = new_id;
        decl_stack_.push_back(new_id);

        return new_id;
    }

    SymbolId SymbolTable::lookup(std::string_view name) const noexcept
    {
        const std::size_t bucket_idx = hash_name(name, buckets_.size());

        SymbolId curr = buckets_[bucket_idx];
        while (curr != INVALID_SYMBOL)
        {
            if (symbols_[curr].name == name)
            {
                return curr;
            }
            curr = symbols_[curr].prev_in_bucket;
        }

        return INVALID_SYMBOL;
    }

    SymbolId SymbolTable::lookup_in_current_scope(std::string_view name) const noexcept
    {
        const std::size_t bucket_idx = hash_name(name, buckets_.size());

        SymbolId curr = buckets_[bucket_idx];
        while (curr != INVALID_SYMBOL)
        {
            if (symbols_[curr].scope != current_scope())
            {
                return INVALID_SYMBOL;
            }

            if (symbols_[curr].name == name)
            {
                return curr;
            }

            curr = symbols_[curr].prev_in_bucket;
        }

        return INVALID_SYMBOL;
    }

    std::uint32_t SymbolTable::add_param_types(std::span<const TypeId> params)
    {
        const std::uint32_t start = static_cast<std::uint32_t>(param_types_.size());
        for (const auto &param : params)
        {
            param_types_.push_back(param);
        }

        return start;
    }

    std::span<const TypeId> SymbolTable::get_param_types(SymbolId func_id) const noexcept
    {
        const Symbol &func = get_symbol(func_id);
        if (func.kind != SymbolKind::Func || func.param_start + func.param_count > param_types_.size())
        {
            return std::span<const TypeId>{};
        }

        return std::span<const TypeId>{param_types_.data() + func.param_start, func.param_count};
    }

    const Symbol &SymbolTable::get_symbol(SymbolId id) const noexcept
    {
        if (id >= symbols_.size())
        {
            return symbols_[INVALID_SYMBOL];
        }

        return symbols_[id];
    }

    const Scope &SymbolTable::get_scope(ScopeId id) const noexcept
    {
        if (id >= scopes_.size())
        {
            return scopes_[GLOBAL_SCOPE];
        }

        return scopes_[id];
    }
} // namespace noralite::compiler
