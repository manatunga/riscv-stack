/// @file types.hpp
/// @brief Canonical type representations, layout metadata, and type interning table for NoraLang.

#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace noralite::compiler
{
    /// @brief Unique index identifying a canonical type entry inside TypeTable.
    using TypeId = std::uint32_t;

    /// @brief Sentinel TypeId representing an invalid or unresolved type.
    constexpr TypeId INVALID_TYPE = 0;

    /// @brief Discriminator for built-in primitive types and compound type constructors.
    enum class TypeKind : std::uint8_t
    {
        Invalid = 0,
        Void,
        Bool,
        Char,
        String,
        U8,
        U16,
        U32,
        I8,
        I16,
        I32,
        Addr,
        Mmio,
        Array
    };

    /// @brief Flat, cache-friendly descriptor storing layout and structural metadata for a type.
    struct Type
    {
        TypeId elem_type = INVALID_TYPE;   ///< Element TypeId when kind is TypeKind::Array; INVALID_TYPE otherwise.
        std::uint32_t size = 0;            ///< Total size in bytes on RV32I (0 for void, invalid, or unsized arrays).
        std::uint32_t align = 0;           ///< Required memory alignment in bytes on RV32I.
        std::uint32_t array_len = 0;       ///< Static element count when has_array_len is true.
        TypeKind kind = TypeKind::Invalid; ///< Semantic category of this type.
        bool has_array_len = false;        ///< True if this array has a known compile-time length.
    };

    /// @brief Arena-backed table owning all built-in and deduplicated compound types.
    class TypeTable
    {
    public:
        /// @brief Constructs the table and pre-populates built-in primitive types at fixed indices.
        TypeTable();

        /// @brief Checks whether the given type is a signed or unsigned integer (u8..u32, i8..i32).
        [[nodiscard]] bool is_integer(TypeId id) const noexcept;

        /// @brief Checks whether the given type is a signed integer (i8, i16, i32).
        [[nodiscard]] bool is_signed(TypeId id) const noexcept;

        /// @brief Checks whether the given type is an unsigned integer (u8, u16, u32).
        [[nodiscard]] bool is_unsigned(TypeId id) const noexcept;

        /// @brief Checks whether the given type is a memory address domain (Addr or Mmio).
        [[nodiscard]] bool is_address(TypeId id) const noexcept;

        /// @brief Returns the canonical TypeId for the error-recovery Invalid type.
        [[nodiscard]] static constexpr TypeId invalid() noexcept { return 0; }

        /// @brief Returns the canonical TypeId for void.
        [[nodiscard]] static constexpr TypeId void_type() noexcept { return 1; }

        /// @brief Returns the canonical TypeId for bool.
        [[nodiscard]] static constexpr TypeId bool_type() noexcept { return 2; }

        /// @brief Returns the canonical TypeId for char.
        [[nodiscard]] static constexpr TypeId char_type() noexcept { return 3; }

        /// @brief Returns the canonical TypeId for string.
        [[nodiscard]] static constexpr TypeId string_type() noexcept { return 4; }

        /// @brief Returns the canonical TypeId for unsigned 8-bit integer (u8).
        [[nodiscard]] static constexpr TypeId u8() noexcept { return 5; }

        /// @brief Returns the canonical TypeId for unsigned 16-bit integer (u16).
        [[nodiscard]] static constexpr TypeId u16() noexcept { return 6; }

        /// @brief Returns the canonical TypeId for unsigned 32-bit integer (u32).
        [[nodiscard]] static constexpr TypeId u32() noexcept { return 7; }

        /// @brief Returns the canonical TypeId for signed 8-bit integer (i8).
        [[nodiscard]] static constexpr TypeId i8() noexcept { return 8; }

        /// @brief Returns the canonical TypeId for signed 16-bit integer (i16).
        [[nodiscard]] static constexpr TypeId i16() noexcept { return 9; }

        /// @brief Returns the canonical TypeId for signed 32-bit integer (i32).
        [[nodiscard]] static constexpr TypeId i32() noexcept { return 10; }

        /// @brief Returns the canonical TypeId for DMEM address pointers (addr).
        [[nodiscard]] static constexpr TypeId addr() noexcept { return 11; }

        /// @brief Returns the canonical TypeId for memory-mapped I/O pointers (mmio).
        [[nodiscard]] static constexpr TypeId mmio() noexcept { return 12; }

        /// @brief Interns an array type array[elem_type, len], deduplicating identical definitions.
        /// @param elem_type Canonical TypeId of each array element.
        /// @param len Optional static element count; std::nullopt denotes an unsized array.
        /// @return Canonical TypeId for the matching or newly allocated array type.
        [[nodiscard]] TypeId intern_array(TypeId elem_type, std::optional<std::uint32_t> len);

        /// @brief Retrieves the immutable Type descriptor for a valid TypeId.
        /// @param id Canonical TypeId index into the table.
        /// @return Const reference to the corresponding Type entry.
        [[nodiscard]] const Type &get(TypeId id) const noexcept;

    private:
        std::vector<Type> types_{};
    };
} // namespace noralite::compiler
