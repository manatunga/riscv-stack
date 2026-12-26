/// @file test_parser.cpp
/// @brief Unit tests for the hybrid recursive-descent and Pratt LL(2) parser and flat-arena AST.

#include <string>
#include <string_view>
#include <vector>

#include "../../src/compiler/parser/ast.hpp"
#include "../../src/compiler/parser/parser.hpp"
#include "test_helpers.hpp"

using namespace noralite::compiler;

namespace
{
    AstArena parse_source(std::string_view src, Diagnostics &diag)
    {
        SourceFile file("test.nora", std::string(src));
        Lexer lexer(file, diag);
        AstArena arena(src.size());
        Parser parser(lexer, arena, diag, file);

        parser.parse_program();
        return arena;
    }
} // namespace

void test_top_level_declarations()
{
    Diagnostics diag{};
    std::string_view src = ("const MAX: u32 = 64;\n"
                            "static ticks: u32 = 0;\n"
                            "extern _bss_start: addr;\n"
                            "extern func context_switch(old_sp: addr, new_sp: addr): void;\n"
                            "struct RingBuffer { head: u32, tail: u32, buf: array[u8, 64] }\n"
                            "enum TrapCause { Timer = 7, External = 11 }\n");

    AstArena arena = parse_source(src, diag);
    const std::vector<NodeIndex> &top_decls = arena.top_level_decls();

    CHECK(!diag.has_errors());
    CHECK(top_decls.size() == 6);

    CHECK(arena.get(top_decls[0]).kind == NodeKind::ConstStmt);
    CHECK(arena.get(top_decls[1]).kind == NodeKind::StaticStmt);
    CHECK(arena.get(top_decls[2]).kind == NodeKind::ExternStmt);

    CHECK(arena.get(top_decls[3]).kind == NodeKind::FuncDecl);
    CHECK(arena.get(top_decls[3]).func_stmt.body_block == INVALID_NODE);
    CHECK(arena.get(top_decls[3]).func_stmt.params_count == 2);

    CHECK(arena.get(top_decls[4]).kind == NodeKind::StructDecl);
    CHECK(arena.get(top_decls[4]).list.list_count == 3);

    CHECK(arena.get(top_decls[5]).kind == NodeKind::EnumDecl);
    CHECK(arena.get(top_decls[5]).list.list_count == 2);
}

void test_operator_precedence_and_associativity()
{
    Diagnostics diag{};
    std::string_view src = "func calc(): void { let x: u32 = 1 + 2 * 3; let y: u32 = a = b = 5; let z: u32 = ctrl !& 0b10 | 1; }";

    AstArena arena = parse_source(src, diag);
    CHECK(!diag.has_errors());

    const AstNode &block = arena.get(arena.get(arena.top_level_decls()[0]).func_stmt.body_block);
    const auto stmts = arena.get_list(block.list.list_start, block.list.list_count);
    CHECK(stmts.size() == 3);

    // 1 + (2 * 3)
    const AstNode &expr1 = arena.get(arena.get(stmts[0]).binding.init_expr);
    CHECK(expr1.kind == NodeKind::BinaryExpr);
    CHECK(expr1.binary.op == TokenKind::Plus);
    CHECK(arena.get(expr1.binary.lhs).kind == NodeKind::IntLiteral);
    CHECK(arena.get(expr1.binary.rhs).kind == NodeKind::BinaryExpr);
    CHECK(arena.get(expr1.binary.rhs).binary.op == TokenKind::Star);

    // Right-associative: a = (b = 5)
    const AstNode &expr2 = arena.get(arena.get(stmts[1]).binding.init_expr);
    CHECK(expr2.kind == NodeKind::AssignExpr);
    CHECK(expr2.binary.op == TokenKind::Assign);
    CHECK(arena.get(expr2.binary.lhs).kind == NodeKind::Identifier);
    CHECK(arena.get(expr2.binary.rhs).kind == NodeKind::AssignExpr);
    CHECK(arena.get(expr2.binary.rhs).binary.op == TokenKind::Assign);

    // Left-associative at same precedence tier: (ctrl !& 0b10) | 1
    const AstNode &expr3 = arena.get(arena.get(stmts[2]).binding.init_expr);
    CHECK(expr3.kind == NodeKind::BinaryExpr);
    CHECK(expr3.binary.op == TokenKind::Pipe);
    CHECK(arena.get(expr3.binary.lhs).kind == NodeKind::BinaryExpr);
    CHECK(arena.get(expr3.binary.lhs).binary.op == TokenKind::BangAmpersand);
    CHECK(arena.get(expr3.binary.rhs).kind == NodeKind::IntLiteral);
}

void test_postfix_calls_indexing_and_casts()
{
    Diagnostics diag{};
    std::string_view src = "func f(arr: array[u32]): u8 { return (arr[0].value() + sizeof(u32)) as u8; }";

    AstArena arena = parse_source(src, diag);
    CHECK(!diag.has_errors());

    const AstNode &block = arena.get(arena.get(arena.top_level_decls()[0]).func_stmt.body_block);
    const auto stmts = arena.get_list(block.list.list_start, block.list.list_count);
    CHECK(stmts.size() == 1);

    const AstNode &ret = arena.get(stmts[0]);
    CHECK(ret.kind == NodeKind::ReturnStmt);

    const AstNode &cast = arena.get(ret.unary.operand);
    CHECK(cast.kind == NodeKind::CastExpr);
    CHECK(cast.binary.op == TokenKind::As);
    CHECK(arena.get(cast.binary.rhs).kind == NodeKind::TypeNamed);

    const AstNode &add = arena.get(cast.binary.lhs);
    CHECK(add.kind == NodeKind::BinaryExpr);
    CHECK(add.binary.op == TokenKind::Plus);
    CHECK(arena.get(add.binary.rhs).kind == NodeKind::SizeofExpr);

    const AstNode &call = arena.get(add.binary.lhs);
    CHECK(call.kind == NodeKind::CallExpr);
    const AstNode &field = arena.get(call.list.extra_node);
    CHECK(field.kind == NodeKind::FieldAccessExpr);
    CHECK(arena.get(field.member.target).kind == NodeKind::IndexExpr);
}

void test_control_flow_and_unsafe_asm()
{
    Diagnostics diag{};
    std::string_view src = ("func kernel_loop(chunk: array[u32]): void {\n"
                            "    if a == 0 { break; } else if a == 1 { continue; } else { return; }\n"
                            "    while x < 10 { x += 1; }\n"
                            "    until done { }\n"
                            "    for item in chunk { }\n"
                            "    loop { unsafe { asm(\"wfi\"); } }\n"
                            "}\n");

    AstArena arena = parse_source(src, diag);
    CHECK(!diag.has_errors());

    const AstNode &block = arena.get(arena.get(arena.top_level_decls()[0]).func_stmt.body_block);
    const auto stmts = arena.get_list(block.list.list_start, block.list.list_count);
    CHECK(stmts.size() == 5);

    const AstNode &if_node = arena.get(stmts[0]);
    CHECK(if_node.kind == NodeKind::IfStmt);
    CHECK(arena.get(if_node.if_stmt.else_branch).kind == NodeKind::IfStmt);

    CHECK(arena.get(stmts[1]).kind == NodeKind::WhileStmt);
    CHECK(arena.get(stmts[2]).kind == NodeKind::UntilStmt);
    CHECK(arena.get(stmts[3]).kind == NodeKind::ForStmt);

    const AstNode &loop_node = arena.get(stmts[4]);
    CHECK(loop_node.kind == NodeKind::LoopStmt);
    const AstNode &loop_body = arena.get(loop_node.unary.operand);
    const auto loop_stmts = arena.get_list(loop_body.list.list_start, loop_body.list.list_count);
    CHECK(loop_stmts.size() == 1);

    const AstNode &unsafe_node = arena.get(loop_stmts[0]);
    CHECK(unsafe_node.kind == NodeKind::UnsafeStmt);
    const AstNode &unsafe_body = arena.get(unsafe_node.unary.operand);
    const auto unsafe_stmts = arena.get_list(unsafe_body.list.list_start, unsafe_body.list.list_count);
    CHECK(unsafe_stmts.size() == 1);
    CHECK(arena.get(unsafe_stmts[0]).kind == NodeKind::AsmStmt);
}

void test_syntax_error_recovery()
{
    Diagnostics diag{};
    std::string_view src = "let bad_top_level = 5;\nfunc valid(): void { return; }\n";

    AstArena arena = parse_source(src, diag);
    CHECK(diag.has_errors());
    CHECK(arena.top_level_decls().size() == 1);
    CHECK(arena.get(arena.top_level_decls()[0]).kind == NodeKind::FuncDecl);
}

int main()
{
    test_top_level_declarations();
    test_operator_precedence_and_associativity();
    test_postfix_calls_indexing_and_casts();
    test_control_flow_and_unsafe_asm();
    test_syntax_error_recovery();

    return 0;
}
