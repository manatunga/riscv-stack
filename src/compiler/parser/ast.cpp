/// @file ast.cpp
/// @brief Implementation of AstArena contiguous node and child-list allocation.

#include "ast.hpp"

namespace noralite::compiler
{
    AstArena::AstArena(std::size_t source_size)
    {
        nodes_.reserve((source_size / 4) + 1);
        nodes_.push_back(AstNode{.kind = NodeKind::Invalid, .unary{}});
    }

    NodeIndex AstArena::alloc(AstNode node)
    {
        nodes_.push_back(node);
        return static_cast<NodeIndex>(nodes_.size() - 1);
    }

    std::uint32_t AstArena::alloc_list(std::span<const NodeIndex> items)
    {
        const auto list_start = static_cast<std::uint32_t>(extra_indices_.size());
        extra_indices_.insert(extra_indices_.end(), items.begin(), items.end());
        return list_start;
    }

    void AstArena::add_top_level(NodeIndex index)
    {
        top_level_decls_.push_back(index);
    }

    const AstNode &AstArena::get(NodeIndex index) const noexcept
    {
        if (index >= nodes_.size())
        {
            return nodes_[INVALID_NODE];
        }

        return nodes_[index];
    }

    std::span<const NodeIndex> AstArena::get_list(std::uint32_t start, std::uint32_t count) const noexcept
    {
        if (count == 0 || start > extra_indices_.size() || count > extra_indices_.size() - start)
        {
            return {};
        }

        return std::span<const NodeIndex>(extra_indices_).subspan(start, count);
    }

    const std::vector<NodeIndex> &AstArena::top_level_decls() const noexcept
    {
        return top_level_decls_;
    }

    std::size_t AstArena::size() const noexcept
    {
        return nodes_.size();
    }

} // namespace noralite::compiler
