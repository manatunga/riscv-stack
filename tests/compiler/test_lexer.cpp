#include <vector>

#include "../../src/compiler/lexer/lexer.hpp"
#include "../../src/compiler/lexer/token.hpp"
#include "test_helpers.hpp"

using namespace noralite::compiler;

namespace
{
    std::vector<Token> collect_tokens(const SourceFile &file, Diagnostics &diag)
    {
        Lexer lexer(file, diag);
        std::vector<Token> tokens{};

        while (true)
        {
            Token tok = lexer.next_token();
            tokens.push_back(tok);

            if (tok.kind == TokenKind::EoF)
            {
                break;
            }
        }

        return tokens;
    }

    std::vector<TokenKind> collect_kinds(std::string_view src, Diagnostics &diag)
    {
        SourceFile file("test.nora", std::string(src));
        std::vector<TokenKind> kinds{};

        std::vector<Token> tokens = collect_tokens(file, diag);
        for (const auto &tok : tokens)
        {
            kinds.push_back(tok.kind);
        }

        return kinds;
    }
}

void test_empty_and_trivia()
{
    Diagnostics diag{};
    std::string_view src = "   \t\r\n // trailing comment without newline";

    std::vector<TokenKind> kinds = collect_kinds(src, diag);
    CHECK(!diag.has_errors());
    CHECK(kinds == std::vector<TokenKind>{TokenKind::EoF});

    SourceFile file("eof.nora", "");
    Lexer lexer(file, diag);

    Token tok1 = lexer.next_token();
    Token tok2 = lexer.next_token();
    CHECK(tok1.kind == TokenKind::EoF);
    CHECK(tok2.kind == TokenKind::EoF);
}

void test_keywords_and_identifiers()
{
    Diagnostics diag{};
    std::string_view src = "func let const static extern struct enum type if else while until for in loop break continue return true false null as sizeof unsafe asm u32 addr mmio _bss_start";

    std::vector<TokenKind> kinds = collect_kinds(src, diag);
    CHECK(kinds[0] == TokenKind::Func);
    CHECK(kinds[1] == TokenKind::Let);
    CHECK(kinds[2] == TokenKind::Const);
    CHECK(kinds[3] == TokenKind::Static);
    CHECK(kinds[4] == TokenKind::Extern);
    CHECK(kinds[5] == TokenKind::Struct);
    CHECK(kinds[6] == TokenKind::Enum);
    CHECK(kinds[7] == TokenKind::Type);
    CHECK(kinds[8] == TokenKind::If);
    CHECK(kinds[9] == TokenKind::Else);
    CHECK(kinds[10] == TokenKind::While);
    CHECK(kinds[11] == TokenKind::Until);
    CHECK(kinds[12] == TokenKind::For);
    CHECK(kinds[13] == TokenKind::In);
    CHECK(kinds[14] == TokenKind::Loop);
    CHECK(kinds[15] == TokenKind::Break);
    CHECK(kinds[16] == TokenKind::Continue);
    CHECK(kinds[17] == TokenKind::Return);
    CHECK(kinds[18] == TokenKind::True);
    CHECK(kinds[19] == TokenKind::False);
    CHECK(kinds[20] == TokenKind::Null);
    CHECK(kinds[21] == TokenKind::As);
    CHECK(kinds[22] == TokenKind::Sizeof);
    CHECK(kinds[23] == TokenKind::Unsafe);
    CHECK(kinds[24] == TokenKind::Asm);
    CHECK(kinds[25] == TokenKind::Identifier);
    CHECK(kinds[26] == TokenKind::Identifier);
    CHECK(kinds[27] == TokenKind::Identifier);
    CHECK(kinds[28] == TokenKind::Identifier);
    CHECK(kinds[29] == TokenKind::EoF);
}

void test_operators_and_punctuation()
{
    Diagnostics diag{};
    std::string_view src = "( ) { } [ ] ; : , . + ++ += - -- -= * *= / /= % & && &= | || |= ^ ~ ! != !& < << <= > >> >= == =";

    std::vector<TokenKind> kinds = collect_kinds(src, diag);
    CHECK(kinds[0] == TokenKind::LParen);
    CHECK(kinds[1] == TokenKind::RParen);
    CHECK(kinds[2] == TokenKind::LBrace);
    CHECK(kinds[3] == TokenKind::RBrace);
    CHECK(kinds[4] == TokenKind::LBracket);
    CHECK(kinds[5] == TokenKind::RBracket);
    CHECK(kinds[6] == TokenKind::Semicolon);
    CHECK(kinds[7] == TokenKind::Colon);
    CHECK(kinds[8] == TokenKind::Comma);
    CHECK(kinds[9] == TokenKind::Dot);
    CHECK(kinds[10] == TokenKind::Plus);
    CHECK(kinds[11] == TokenKind::PlusPlus);
    CHECK(kinds[12] == TokenKind::PlusEqual);
    CHECK(kinds[13] == TokenKind::Minus);
    CHECK(kinds[14] == TokenKind::MinusMinus);
    CHECK(kinds[15] == TokenKind::MinusEqual);
    CHECK(kinds[16] == TokenKind::Star);
    CHECK(kinds[17] == TokenKind::StarEqual);
    CHECK(kinds[18] == TokenKind::Slash);
    CHECK(kinds[19] == TokenKind::SlashEqual);
    CHECK(kinds[20] == TokenKind::Percent);
    CHECK(kinds[21] == TokenKind::Ampersand);
    CHECK(kinds[22] == TokenKind::AndAnd);
    CHECK(kinds[23] == TokenKind::AndEqual);
    CHECK(kinds[24] == TokenKind::Pipe);
    CHECK(kinds[25] == TokenKind::OrOr);
    CHECK(kinds[26] == TokenKind::OrEqual);
    CHECK(kinds[27] == TokenKind::Caret);
    CHECK(kinds[28] == TokenKind::Tilde);
    CHECK(kinds[29] == TokenKind::Bang);
    CHECK(kinds[30] == TokenKind::BangEqual);
    CHECK(kinds[31] == TokenKind::BangAmpersand);
    CHECK(kinds[32] == TokenKind::Less);
    CHECK(kinds[33] == TokenKind::ShiftLeft);
    CHECK(kinds[34] == TokenKind::LessEqual);
    CHECK(kinds[35] == TokenKind::Greater);
    CHECK(kinds[36] == TokenKind::ShiftRight);
    CHECK(kinds[37] == TokenKind::GreaterEqual);
    CHECK(kinds[38] == TokenKind::EqualEqual);
    CHECK(kinds[39] == TokenKind::Assign);
    CHECK(kinds[40] == TokenKind::EoF);
}

void test_literals_and_error_recovery()
{
    Diagnostics diag{};
    std::string_view src = "0 42 0x20000000 0b1001 \"hello\\n\" 'O' '\\n'";

    std::vector<TokenKind> kinds = collect_kinds(src, diag);
    CHECK(kinds[0] == TokenKind::IntLiteral);
    CHECK(kinds[1] == TokenKind::IntLiteral);
    CHECK(kinds[2] == TokenKind::IntLiteral);
    CHECK(kinds[3] == TokenKind::IntLiteral);
    CHECK(kinds[4] == TokenKind::StringLiteral);
    CHECK(kinds[5] == TokenKind::CharLiteral);
    CHECK(kinds[6] == TokenKind::CharLiteral);
    CHECK(kinds[7] == TokenKind::EoF);
    CHECK(!diag.has_errors());

    std::string_view err_src = "0x 0b2 123abc '' 'ab' \"unterminated";

    std::vector<TokenKind> err_kinds = collect_kinds(err_src, diag);
    CHECK(diag.has_errors());
    CHECK(diag.entries().size() == 6);
    CHECK(diag.entries()[0].code == ErrorCode::LEX_INVALID_NUMBER);
    CHECK(diag.entries()[1].code == ErrorCode::LEX_INVALID_NUMBER);
    CHECK(diag.entries()[2].code == ErrorCode::LEX_INVALID_NUMBER);
    CHECK(diag.entries()[3].code == ErrorCode::LEX_UNTERMINATED_CHAR);
    CHECK(diag.entries()[4].code == ErrorCode::LEX_UNTERMINATED_CHAR);
    CHECK(diag.entries()[5].code == ErrorCode::LEX_UNTERMINATED_STRING);
}

void test_full_noralang_snippet()
{
    Diagnostics diag{};
    std::string_view src = ("let timer_ctrl: mmio = 0x20000000;\n"
                            "let timer_cmp: mmio = 0x20000004;\n\n"
                            "func timer_init(const ticks: u32): void {\n"
                            "timer_cmp.write(ticks);\n"
                            "let ctrl: u32 = timer_ctrl.value();\n"
                            "ctrl = ctrl | 0b101;\n"
                            "ctrl = ctrl !& 0b10;\n"
                            "timer_ctrl.write(ctrl);\n}");
    SourceFile file{"timer_init.nora", std::string(src)};

    std::vector<Token> tokens = collect_tokens(file, diag);
    CHECK(!diag.has_errors());
    CHECK(tokens[0].kind == TokenKind::Let);            ///< 'let'
    CHECK(tokens[1].kind == TokenKind::Identifier);     ///< 'timer_ctrl'
    CHECK(tokens[2].kind == TokenKind::Colon);          ///< ':'
    CHECK(tokens[10].kind == TokenKind::Identifier);    ///< 'mmio'
    CHECK(tokens[11].kind == TokenKind::Assign);        ///< '='
    CHECK(tokens[12].kind == TokenKind::IntLiteral);    ///< '0x20000004'
    CHECK(tokens[13].kind == TokenKind::Semicolon);     ///< ';'
    CHECK(tokens[14].kind == TokenKind::Func);          ///< 'func'
    CHECK(tokens[15].kind == TokenKind::Identifier);    ///< 'timer_init'
    CHECK(tokens[16].kind == TokenKind::LParen);        ///< '('
    CHECK(tokens[17].kind == TokenKind::Const);         ///< 'const'
    CHECK(tokens[23].kind == TokenKind::Identifier);    ///< 'void'
    CHECK(tokens[24].kind == TokenKind::LBrace);        ///< '{'
    CHECK(tokens[26].kind == TokenKind::Dot);           ///< '.'
    CHECK(tokens[27].kind == TokenKind::Identifier);    ///< 'write'
    CHECK(tokens[30].kind == TokenKind::RParen);        ///< ')'
    CHECK(tokens[39].kind == TokenKind::Identifier);    ///< 'value'
    CHECK(tokens[46].kind == TokenKind::Pipe);          ///< '|'
    CHECK(tokens[52].kind == TokenKind::BangAmpersand); ///< '!&'
    CHECK(tokens[62].kind == TokenKind::RBrace);        ///< '}'

    CHECK(file.extract_source(tokens[1].start, tokens[1].end) == "timer_ctrl");
}

int main()
{
    test_empty_and_trivia();
    test_keywords_and_identifiers();
    test_operators_and_punctuation();
    test_literals_and_error_recovery();
    test_full_noralang_snippet();

    return 0;
}