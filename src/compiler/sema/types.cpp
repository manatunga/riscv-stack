/// @file types.cpp
/// @brief Implementation of TypeTable initialization, type predicates, and array type interning.

#include "types.hpp"

namespace noralite::compiler
{
    /// @brief Initializes the TypeTable and registers all 13 built-in primitive types at indices 0..12.
    TypeTable::TypeTable()
    {
        types_.reserve(32);

        types_.push_back(Type{});
        types_.push_back({
            .kind = TypeKind::Void,
        });
        types_.push_back({
            .size = 1,
            .align = 1,
            .kind = TypeKind::Bool,
        });
        types_.push_back({
            .size = 1,
            .align = 1,
            .kind = TypeKind::Char,
        });
        types_.push_back({
            .size = 4,
            .align = 4,
            .kind = TypeKind::String,
        });
        types_.push_back({
            .size = 1,
            .align = 1,
            .kind = TypeKind::U8,
        });
        types_.push_back({
            .size = 2,
            .align = 2,
            .kind = TypeKind::U16,
        });
        types_.push_back({
            .size = 4,
            .align = 4,
            .kind = TypeKind::U32,
        });
        types_.push_back({
            .size = 1,
            .align = 1,
            .kind = TypeKind::I8,
        });
        types_.push_back({
            .size = 2,
            .align = 2,
            .kind = TypeKind::I16,
        });
        types_.push_back({
            .size = 4,
            .align = 4,
            .kind = TypeKind::I32,
        });
        types_.push_back({
            .size = 4,
            .align = 4,
            .kind = TypeKind::Addr,
        });
        types_.push_back({
            .size = 4,
            .align = 4,
            .kind = TypeKind::Mmio,
        });
    }

    /// @brief Retrieves the Type descriptor at the given index, falling back to Invalid if out of bounds.
    const Type &TypeTable::get(TypeId id) const noexcept
    {
        if (id >= types_.size())
        {
            return types_[invalid()];
        }

        return types_[id];
    }

    /// @brief Returns true if the given TypeId corresponds to a signed integer (i8, i16, i32).
    bool TypeTable::is_signed(TypeId id) const noexcept
    {
        const Type &t = get(id);
        switch (t.kind)
        {
        case TypeKind::I8:
        case TypeKind::I16:
        case TypeKind::I32:
            return true;
        default:
            return false;
        }
    }

    /// @brief Returns true if the given TypeId corresponds to an unsigned integer (u8, u16, u32).
    bool TypeTable::is_unsigned(TypeId id) const noexcept
    {
        const Type &t = get(id);
        switch (t.kind)
        {
        case TypeKind::U8:
        case TypeKind::U16:
        case TypeKind::U32:
            return true;
        default:
            return false;
        }
    }

    /// @brief Returns true if the given TypeId corresponds to any signed or unsigned integer type.
    bool TypeTable::is_integer(TypeId id) const noexcept
    {
        return is_signed(id) || is_unsigned(id);
    }

    /// @brief Returns true if the given TypeId corresponds to a memory address type (Addr or Mmio).
    bool TypeTable::is_address(TypeId id) const noexcept
    {
        const Type &t = get(id);
        switch (t.kind)
        {
        case TypeKind::Addr:
        case TypeKind::Mmio:
            return true;
        default:
            return false;
        }
    }

    /// @brief Deduplicates or allocates a canonical TypeId for array[elem_type, len].
    TypeId TypeTable::intern_array(TypeId elem_type, std::optional<std::uint32_t> len)
    {
        if (elem_type == invalid() || elem_type == void_type() || elem_type >= types_.size())
        {
            return invalid();
        }

        const bool has_len = len.has_value();
        const std::uint32_t count = len.value_or(0);

        for (std::size_t i = 13; i < types_.size(); ++i)
        {
            if (
                types_[i].kind == TypeKind::Array &&
                types_[i].elem_type == elem_type &&
                types_[i].has_array_len == has_len &&
                (!has_len || types_[i].array_len == count))
            {
                return static_cast<TypeId>(i);
            }
        }

        const Type &elem = get(elem_type);
        const std::uint32_t align = elem.align;
        const std::uint32_t size = has_len ? (elem.size * count) : 0;

        types_.push_back({
            .elem_type = elem_type,
            .size = size,
            .align = align,
            .array_len = count,
            .kind = TypeKind::Array,
            .has_array_len = has_len,
        });

        return static_cast<TypeId>(types_.size() - 1);
    }
} // namespace noralite::compiler
