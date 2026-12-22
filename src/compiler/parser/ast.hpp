/// @file ast.hpp
/// @brief Flat-arena AST node definitions, tagged union payloads, and contiguous storage.

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "../lexer/token.hpp"

namespace noralite::compiler
{
    /// @brief Index identifying an AstNode inside an AstArena.
    using NodeIndex = std::uint32_t;

    /// @brief Sentinel index representing a null or absent AST node.
    constexpr NodeIndex INVALID_NODE = 0;

    /// @brief Categorizes every type, expression, statement, and declaration node in the AST.
    enum class NodeKind : std::uint8_t
    {
        Invalid = 0,      ///< Sentinel or error-recovery placeholder node.
        TypeNamed,        ///< Named type reference (e.g., u32, addr, mmio, RingBuffer).
        TypeArray,        ///< Slice (array[T]) or fixed-size array (array[T, N]) type.
        IntLiteral,       ///< Integer literal expression.
        StringLiteral,    ///< String literal expression.
        CharLiteral,      ///< Character literal expression.
        BoolLiteral,      ///< Boolean literal ('true' or 'false').
        NullLiteral,      ///< Zero-address literal ('null').
        Identifier,       ///< Variable, constant, or function name reference.
        UnaryExpr,        ///< Prefix unary operation (-, !, ~).
        PostfixUnaryExpr, ///< Postfix unary operation (++, --)
        BinaryExpr,       ///< Infix binary operation (+, -, *, /, &, |, !&, ==, etc.).
        AssignExpr,       ///< Assignment or compound assignment (=, +=, -=, |=, &=, etc.).
        CallExpr,         ///< Function or intrinsic method invocation.
        FieldAccessExpr,  ///< Dot member access expression (target.member).
        IndexExpr,        ///< Subscript indexing expression (lhs[rhs]).
        CastExpr,         ///< Explicit type conversion expression (lhs as rhs).
        SizeofExpr,       ///< Compile-time byte size query (sizeof(type)).
        BlockStmt,        ///< Brace-delimited sequence of statements.
        ExprStmt,         ///< Standalone expression evaluated as a statement.
        LetStmt,          ///< Mutable local variable declaration ('let').
        ConstStmt,        ///< Compile-time constant declaration ('const').
        StaticStmt,       ///< Global mutable storage declaration ('static').
        ExternStmt,       ///< External linker symbol declaration ('extern').
        ReturnStmt,       ///< Function return statement ('return').
        BreakStmt,        ///< Loop termination statement ('break').
        ContinueStmt,     ///< Loop iteration skip statement ('continue').
        IfStmt,           ///< Conditional branch statement ('if' / 'else').
        WhileStmt,        ///< Pre-condition loop statement ('while').
        UntilStmt,        ///< Negated pre-condition loop statement ('until').
        ForStmt,          ///< Slice/range iteration statement ('for item in iter').
        LoopStmt,         ///< Unconditional infinite loop statement ('loop').
        UnsafeStmt,       ///< Privileged low-level code block ('unsafe').
        AsmStmt,          ///< Inline RV32I assembly statement ('asm').
        FuncDecl,         ///< Top-level function declaration ('func').
        ParamDecl,        ///< Function parameter declaration (name: Type).
        StructDecl,       ///< Composite structure type declaration ('struct').
        FieldDecl,        ///< Structure member field declaration (name: Type).
        EnumDecl          ///< Enumerated type declaration ('enum').
    };

    /// @brief Payload for single-operand expressions and statements (UnaryExpr, ReturnStmt, ExprStmt, UnsafeStmt, SizeofExpr).
    struct UnaryPayload
    {
        NodeIndex operand = INVALID_NODE;  ///< Child expression or type node.
        TokenKind op = TokenKind::Invalid; ///< Operator token kind (if applicable).
    };

    /// @brief Payload for two-operand expressions and condition-body loops (BinaryExpr, AssignExpr, IndexExpr, CastExpr, WhileStmt, UntilStmt).
    struct BinaryPayload
    {
        NodeIndex lhs = INVALID_NODE;      ///< Left-hand operand or loop condition node.
        NodeIndex rhs = INVALID_NODE;      ///< Right-hand operand, target type, or loop body block.
        TokenKind op = TokenKind::Invalid; ///< Binary or assignment operator token kind.
    };

    /// @brief Payload for conditional branch statements (IfStmt).
    struct IfPayload
    {
        NodeIndex cond = INVALID_NODE;        ///< Branch condition expression node.
        NodeIndex then_branch = INVALID_NODE; ///< Block executed when condition evaluates true.
        NodeIndex else_branch = INVALID_NODE; ///< Optional else block or chained IfStmt (INVALID_NODE if absent).
    };

    /// @brief Payload for member accesses (FieldAccessExpr).
    struct MemberPayload
    {
        Token member_name{};             ///< Field name token.
        NodeIndex target = INVALID_NODE; ///< Base object expression.
    };

    /// @brief Payload for named declarations and bindings (LetStmt, ConstStmt, StaticStmt, ExternStmt, ParamDecl, FieldDecl).
    struct BindingPayload
    {
        Token name{};                       ///< Declared identifier token.
        NodeIndex type_node = INVALID_NODE; ///< Annotated type node (INVALID_NODE if inferred).
        NodeIndex init_expr = INVALID_NODE; ///< Initializer expression node (INVALID_NODE if uninitialized).
    };

    /// @brief Payload for iteration loops (ForStmt).
    struct ForPayload
    {
        Token item_name{};                   ///< Loop variable identifier token.
        NodeIndex iter_expr = INVALID_NODE;  ///< Iterable slice or array expression node.
        NodeIndex body_block = INVALID_NODE; ///< Loop body block node.
    };

    /// @brief Payload for variable-length child lists (BlockStmt, CallExpr, StructDecl, EnumDecl).
    struct ListPayload
    {
        Token name{};                        ///< Declaration name token (for StructDecl / EnumDecl).
        std::uint32_t list_start = 0;        ///< Starting offset in AstArena's extra_indices_ buffer.
        std::uint32_t list_count = 0;        ///< Number of child NodeIndex entries in the list.
        NodeIndex extra_node = INVALID_NODE; ///< Auxiliary node (e.g., callee expression for CallExpr).
    };

    /// @brief Payload for function declarations (FuncDecl).
    struct FuncPayload
    {
        Token name{};                         ///< Function identifier token.
        std::uint32_t params_start = 0;       ///< Starting offset of ParamDecl nodes in extra_indices_.
        std::uint32_t params_count = 0;       ///< Number of function parameters.
        NodeIndex return_type = INVALID_NODE; ///< Return type node (INVALID_NODE if omitted).
        NodeIndex body_block = INVALID_NODE;  ///< Function body BlockStmt node.
    };

    /// @brief Fixed-size AST node stored contiguously inside an AstArena.
    struct AstNode
    {
        NodeKind kind = NodeKind::Invalid; ///< Tag identifying which union payload is active.
        std::uint32_t start = 0;           ///< Starting byte offset in the source file (inclusive).
        std::uint32_t end = 0;             ///< Ending byte offset in the source file (exclusive).

        union
        {
            UnaryPayload unary;     ///< Active for UnaryExpr, ReturnStmt, ExprStmt, UnsafeStmt, SizeofExpr.
            BinaryPayload binary;   ///< Active for BinaryExpr, AssignExpr, IndexExpr, CastExpr, WhileStmt, UntilStmt.
            IfPayload if_stmt;      ///< Active for IfStmt.
            MemberPayload member;   ///< Active for FieldAccessExpr and TypeArray.
            BindingPayload binding; ///< Active for LetStmt, ConstStmt, StaticStmt, ExternStmt, ParamDecl, FieldDecl.
            ForPayload for_stmt;    ///< Active for ForStmt.
            ListPayload list;       ///< Active for BlockStmt, CallExpr, StructDecl, EnumDecl.
            FuncPayload func_stmt;  ///< Active for FuncDecl.
        };
    };

    /// @brief Contiguous flat-arena storage owning all AST nodes and flattened child index lists.
    class AstArena
    {
    public:
        /// @brief Constructs an AstArena, pre-reserving capacity and reserving slot 0 as INVALID_NODE.
        /// @param source_size Approximate source byte length used to estimate initial node capacity.
        explicit AstArena(std::size_t source_size = 0);

        /// @brief Appends a new AstNode into the arena and returns its index.
        /// @param node The AstNode value to store.
        /// @return Allocated NodeIndex identifying the stored node.
        [[nodiscard]] NodeIndex alloc(AstNode node);

        /// @brief Flattens a slice of child NodeIndex values into contiguous extra storage.
        /// @param items Span of child node indices to append.
        /// @return Starting offset in extra_indices_ for the stored list.
        [[nodiscard]] std::uint32_t alloc_list(std::span<const NodeIndex> items);

        /// @brief Registers a top-level declaration node index at file scope.
        /// @param index NodeIndex of the top-level declaration.
        void add_top_level(NodeIndex index);

        /// @brief Retrieves a read-only reference to the AstNode at the given index.
        /// @param index NodeIndex to look up (returns INVALID_NODE sentinel if out of bounds).
        /// @return Constant reference to the requested AstNode.
        [[nodiscard]] const AstNode &get(NodeIndex index) const noexcept;

        /// @brief Returns a zero-copy span over a flattened list of child NodeIndex entries.
        /// @param start Starting offset in extra_indices_.
        /// @param count Number of elements to view.
        /// @return Span of child NodeIndex values (or empty if out of bounds).
        [[nodiscard]] std::span<const NodeIndex> get_list(std::uint32_t start, std::uint32_t count) const noexcept;

        /// @brief Returns all top-level declaration node indices registered in this arena.
        /// @return Constant reference to the top-level declaration index list.
        [[nodiscard]] const std::vector<NodeIndex> &top_level_decls() const noexcept;

        /// @brief Returns the total number of slots currently allocated in the arena (including slot 0).
        /// @return Number of nodes in nodes_.
        [[nodiscard]] std::size_t size() const noexcept;

    private:
        std::vector<AstNode> nodes_{};             ///< Contiguous storage for all AST nodes (slot 0 is INVALID_NODE).
        std::vector<NodeIndex> extra_indices_{};   ///< Flattened child index lists for variable-length nodes.
        std::vector<NodeIndex> top_level_decls_{}; ///< Ordered list of top-level declaration node indices.
    };

} // namespace noralite::compiler
