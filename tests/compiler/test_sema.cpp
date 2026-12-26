#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "../../src/compiler/parser/ast.hpp"
#include "../../src/compiler/parser/parser.hpp"
#include "../../src/compiler/sema/analyzer.hpp"
#include "../../src/compiler/sema/symbol_table.hpp"
#include "../../src/compiler/sema/types.hpp"
#include "test_helpers.hpp"

using namespace noralite::compiler;

namespace
{
    /// @brief Owns all compiler pipeline state for a single end-to-end semantic test run.
    struct SemaTestResult
    {
        bool success = false;
        SourceFile source_file;
        Diagnostics diagnostics{};
        AstArena arena;
        Analyzer analyzer;

        /// @brief Constructs the pipeline state in place so Analyzer references never dangle.
        explicit SemaTestResult(std::string_view src)
            : source_file("test.nora", std::string(src)),
              arena(src.size()),
              analyzer(arena, source_file, diagnostics)
        {
        }
    };

    /// @brief Checks whether any recorded diagnostic matches the expected ErrorCode.
    [[nodiscard]] bool has_error(const Diagnostics &diag, ErrorCode expected) noexcept
    {
        for (const Diagnostic &entry : diag.entries())
        {
            if (entry.code == expected)
            {
                return true;
            }
        }
        return false;
    }

    /// @brief Lexes, parses, and runs semantic analysis on an in-memory NoraLang snippet.
    [[nodiscard]] std::unique_ptr<SemaTestResult> run_sema(std::string_view src)
    {
        auto result = std::make_unique<SemaTestResult>(src);

        Lexer lexer(result->source_file, result->diagnostics);
        Parser parser(lexer, result->arena, result->diagnostics, result->source_file);

        parser.parse_program();
        result->success = result->analyzer.analyze();

        return result;
    }
} // namespace

void test_type_table()
{
    TypeTable types{};

    CHECK(types.get(types.u8()).size == 1 && types.get(types.u8()).align == 1);
    CHECK(types.get(types.u16()).size == 2 && types.get(types.u16()).align == 2);
    CHECK(types.get(types.u32()).size == 4 && types.get(types.u32()).align == 4);
    CHECK(types.get(types.addr()).size == 4 && types.get(types.mmio()).size == 4);
    CHECK(types.is_integer(types.i32()) && types.is_signed(types.i32()) && !types.is_unsigned(types.i32()));
    CHECK(types.is_address(types.addr()) && types.is_address(types.mmio()) && !types.is_address(types.u32()));

    const TypeId arr1 = types.intern_array(types.u8(), 16);
    const TypeId arr2 = types.intern_array(types.u8(), 16);
    CHECK(arr1 != INVALID_TYPE && arr1 == arr2);
    CHECK(types.get(arr1).size == 16 && types.get(arr1).align == 1 && types.get(arr1).has_array_len);

    const TypeId unsized = types.intern_array(types.u8(), std::nullopt);
    CHECK(unsized != arr1 && types.get(unsized).size == 0 && !types.get(unsized).has_array_len);

    CHECK(types.intern_array(types.void_type(), 4) == INVALID_TYPE);
}

void test_symbol_table()
{
    SymbolTable syms{};

    const auto g_x = syms.declare({
        .name = "x",
        .type = 7, ///< 'u32'
        .kind = SymbolKind::Var,
    });
    CHECK(g_x.has_value() && syms.lookup("x") == *g_x);
    CHECK(!syms.declare({
                            .name = "x",
                            .type = 7,
                            .kind = SymbolKind::Var,
                        })
               .has_value());

    static_cast<void>(syms.enter_scope());

    const auto inner_x = syms.declare({
        .name = "x",
        .type = 5,
        .kind = SymbolKind::Var,
    });
    const auto inner_y = syms.declare({
        .name = "y",
        .type = 2,
        .kind = SymbolKind::Var,
    });
    CHECK(inner_x.has_value() && inner_y.has_value());
    CHECK(syms.lookup("x") == *inner_x && syms.lookup("y") == *inner_y);

    syms.exit_scope();
    CHECK(syms.lookup("x") == *g_x);
    CHECK(syms.lookup("y") == INVALID_SYMBOL);

    const std::array<TypeId, 2> params = {5, 7};
    const std::uint32_t p_start = syms.add_param_types(params);

    const auto fn = syms.declare({
        .name = "foo",
        .type = 1,
        .param_start = p_start,
        .param_count = 2,
        .kind = SymbolKind::Func,
    });
    CHECK(fn.has_value());

    const auto span = syms.get_param_types(*fn);
    CHECK(span.size() == 2 && span[0] == 5 && span[1] == 7);
}

void test_valid_kernel_program()
{
    std::string_view src = R"(// 1. Hardware MMIO & buffer size constants (tests Pass 1 ConstStmt + const evaluation)
const UART_TX: mmio = 0x10000000;
const UART_STATUS: mmio = 0x10000004;
const RING_CAP: u32 = 4;

// 2. Kernel entry point calling a function declared BELOW it (tests Pass 1 forward reference)
func kernel_main(): u32 {
    let tx_buf: array[u8, RING_CAP];
    tx_buf[0] = 79 as u8;   // 'O'
    tx_buf[1] = 75 as u8;   // 'K'
    tx_buf[2] = 10 as u8;   // '\n'
    tx_buf[3] = 0 as u8;

    let scratch_dmem: addr = 0x00001000;
    let next_word: addr = scratch_dmem + 4;

    if next_word > scratch_dmem {
        let ok: bool = uart_write_all(UART_TX, tx_buf);
        if ok {
            return 0;
        } else {
            return 1;
        }
    } else {
        return 2;
    }
}

// 3. Helper declared after kernel_main (tests array param, for-loop, mmio offset, cast, unsafe asm)
func uart_write_all(port: mmio, data: array[u8, RING_CAP]): bool {
    let status_reg: mmio = port + 4;
    let count: u32 = 0;

    for byte_val in data {
        if byte_val == (0 as u8) {
            break;
        }
        let widened: u32 = byte_val as u32;
        count += widened;
    }

    unsafe {
        asm("nop");
    }

    if status_reg != null {
        return true;
    } else {
        return false;
    }
}
)";

    auto res = run_sema(src);
    if (!res->success)
    {
        res->diagnostics.render(res->source_file);
    }
    CHECK(res->success);
    CHECK(res->diagnostics.entries().empty());
}

void test_scoping_and_duplicate_errors()
{
    auto r1 = run_sema("func f(): void { let a: u32 = missing; }");
    CHECK(!r1->success && has_error(r1->diagnostics, ErrorCode::SEMA_UNDEFINED_SYMBOL));

    auto r2 = run_sema("func f(): void { if true { let x: u32 = 1; } let y: u32 = x; }");
    CHECK(!r2->success && has_error(r2->diagnostics, ErrorCode::SEMA_UNDEFINED_SYMBOL));

    auto r3 = run_sema("func f(): void { let x: u32 = 1; let x: u32 = 2; }");
    CHECK(!r3->success && has_error(r3->diagnostics, ErrorCode::SEMA_DUPLICATE_SYMBOL));

    auto r4 = run_sema("func f(): void {} func f(): void {}");
    CHECK(!r4->success && has_error(r4->diagnostics, ErrorCode::SEMA_DUPLICATE_SYMBOL));
}

void test_type_and_domain_mismatches()
{
    auto r1 = run_sema("func f(a: addr, m: mmio): bool { return a == m; }");
    CHECK(!r1->success && has_error(r1->diagnostics, ErrorCode::SEMA_TYPE_MISMATCH));

    auto r2 = run_sema("func f(m: mmio): void { let a: addr = m; }");
    CHECK(!r2->success && has_error(r2->diagnostics, ErrorCode::SEMA_TYPE_MISMATCH));

    auto r3 = run_sema("func f(a: u8): void { let b: u32 = a; }");
    CHECK(!r3->success && has_error(r3->diagnostics, ErrorCode::SEMA_TYPE_MISMATCH));

    auto r4 = run_sema("func f(): void { let x: i32 = 0xFFFFFFFF; }");
    CHECK(!r4->success && has_error(r4->diagnostics, ErrorCode::SEMA_TYPE_MISMATCH));

    auto r5 = run_sema("func g(a: u32): void {} func f(): void { g(1, 2); }");
    CHECK(!r5->success && has_error(r5->diagnostics, ErrorCode::SEMA_INVALID_ARG_COUNT));

    auto r6 = run_sema("func f(x: u32): u32 { return x[0]; }");
    CHECK(!r6->success && has_error(r6->diagnostics, ErrorCode::SEMA_INVALID_INDEX_ACCESS));

    auto r7 = run_sema("func f(n: u32): void { let a: array[u8, n]; }");
    CHECK(!r7->success && has_error(r7->diagnostics, ErrorCode::SEMA_CONST_EVAL_FAILED));
}

void test_lvalue_mutability_and_control_flow()
{
    auto r1 = run_sema("func f(): void { 5 = 10; }");
    CHECK(!r1->success && has_error(r1->diagnostics, ErrorCode::PARSE_INVALID_ASSIGN_TARGET));

    auto r2 = run_sema("func f(p: u32): void { p = 2; }");
    CHECK(!r2->success && has_error(r2->diagnostics, ErrorCode::SEMA_IMMUTABLE_ASSIGNMENT));

    auto r3 = run_sema("func f(): void { break; }");
    CHECK(!r3->success && has_error(r3->diagnostics, ErrorCode::SEMA_INVALID_CONTROL_FLOW));

    auto r4 = run_sema("func f(c: bool): u32 { if c { return 1; } }");
    CHECK(!r4->success && has_error(r4->diagnostics, ErrorCode::SEMA_MISSING_RETURN));

    auto r5 = run_sema("func f(): void { asm(\"nop\"); }");
    CHECK(!r5->success && has_error(r5->diagnostics, ErrorCode::SEMA_UNSAFE_REQUIRED));

    auto r6 = run_sema("func f(): u32 { return 1; let dead: u32 = 2; }");
    CHECK(r6->success && has_error(r6->diagnostics, ErrorCode::WARN_UNREACHABLE_CODE));
}

int main()
{
    test_type_table();
    test_symbol_table();
    test_valid_kernel_program();
    test_scoping_and_duplicate_errors();
    test_type_and_domain_mismatches();
    test_lvalue_mutability_and_control_flow();

    return 0;
}