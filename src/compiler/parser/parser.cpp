/// @file parser.cpp
/// @brief Implementation of the recursive-descent statement parser and Pratt expression parser.

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "parser.hpp"

namespace noralite::compiler
{
    namespace
    {
        /// @brief Returns the left and right Pratt binding powers for an infix operator token.
        /// @param kind Infix operator TokenKind to inspect.
        /// @return Pair of {left_bp, right_bp} if kind is an infix operator, or std::nullopt otherwise.
        constexpr std::optional<std::pair<int, int>> get_binding_power(TokenKind kind) noexcept
        {
            switch (kind)
            {
            case TokenKind::Assign:
            case TokenKind::PlusEqual:
            case TokenKind::MinusEqual:
            case TokenKind::StarEqual:
            case TokenKind::SlashEqual:
            case TokenKind::OrEqual:
            case TokenKind::AndEqual:
                return std::pair<int, int>{2, 1};

            case TokenKind::OrOr:
                return std::pair<int, int>{3, 4};

            case TokenKind::AndAnd:
                return std::pair<int, int>{5, 6};

            case TokenKind::Pipe:
            case TokenKind::BangAmpersand:
                return std::pair<int, int>{7, 8};

            case TokenKind::Caret:
                return std::pair<int, int>{9, 10};

            case TokenKind::Ampersand:
                return std::pair<int, int>{11, 12};

            case TokenKind::EqualEqual:
            case TokenKind::BangEqual:
                return std::pair<int, int>{13, 14};

            case TokenKind::Less:
            case TokenKind::LessEqual:
            case TokenKind::Greater:
            case TokenKind::GreaterEqual:
                return std::pair<int, int>{15, 16};

            case TokenKind::ShiftLeft:
            case TokenKind::ShiftRight:
                return std::pair<int, int>{17, 18};

            case TokenKind::Plus:
            case TokenKind::Minus:
                return std::pair<int, int>{19, 20};

            case TokenKind::Star:
            case TokenKind::Slash:
            case TokenKind::Percent:
                return std::pair<int, int>{21, 22};

            case TokenKind::As:
                return std::pair<int, int>{23, 24};

            default:
                return std::nullopt;
            }
        }

        /// @brief Classifies an infix operator token as either an assignment or binary expression node kind.
        /// @param kind Infix operator TokenKind.
        /// @return NodeKind::AssignExpr for assignment operators, or NodeKind::BinaryExpr otherwise.
        constexpr NodeKind assign_or_binary(TokenKind kind) noexcept
        {
            switch (kind)
            {
            case TokenKind::Assign:
            case TokenKind::PlusEqual:
            case TokenKind::MinusEqual:
            case TokenKind::StarEqual:
            case TokenKind::SlashEqual:
            case TokenKind::OrEqual:
            case TokenKind::AndEqual:
                return NodeKind::AssignExpr;

            default:
                return NodeKind::BinaryExpr;
            }
        }
    } // namespace

    Parser::Parser(
        Lexer &lexer,
        AstArena &arena,
        Diagnostics &diagnostics,
        const SourceFile &source_file)
        : lexer_(lexer),
          arena_(arena),
          diagnostics_(diagnostics),
          source_file_(source_file)
    {
        current_ = lexer_.next_token();
        peek_ = lexer_.next_token();
    }

    bool Parser::is_at_end() const noexcept
    {
        return current_.kind == TokenKind::EoF;
    }

    const Token &Parser::peek() const noexcept
    {
        return current_;
    }

    const Token &Parser::peek_next() const noexcept
    {
        return peek_;
    }

    bool Parser::check(TokenKind kind) const noexcept
    {
        return current_.kind == kind;
    }

    Token Parser::advance()
    {
        const Token prev = current_;
        current_ = peek_;
        peek_ = lexer_.next_token();

        return prev;
    }

    bool Parser::match(TokenKind kind)
    {
        if (check(kind))
        {
            advance();
            return true;
        }

        return false;
    }

    bool Parser::expect(
        TokenKind kind,
        ErrorCode code,
        std::string_view expected,
        std::string_view hint)
    {
        if (!match(kind))
        {
            const Location location = source_file_.calculate_location(current_.start, current_.end);
            const std::string_view lexeme = source_file_.extract_source(current_.start, current_.end);
            diagnostics_.report({
                ErrorSeverity::ERROR,
                code,
                location,
                std::format("expected {}, found '{}'", expected, lexeme),
                hint.empty() ? std::nullopt : std::optional<std::string>(std::string(hint)),
            });
            return false;
        }

        return true;
    }

    void Parser::skip_to_next_line()
    {
        constexpr std::array<TokenKind, 8> sync_tokens{
            TokenKind::RBrace,
            TokenKind::Func,
            TokenKind::Struct,
            TokenKind::Enum,
            TokenKind::Const,
            TokenKind::Static,
            TokenKind::Extern,
            TokenKind::Type,
        };

        while (!is_at_end())
        {
            if (current_.kind == TokenKind::Semicolon)
            {
                advance();
                return;
            }
            if (std::ranges::find(sync_tokens, current_.kind) != sync_tokens.end())
            {
                return;
            }
            advance();
        }
    }

    void Parser::parse_program()
    {
        while (!is_at_end())
        {
            NodeIndex decl = INVALID_NODE;
            switch (peek().kind)
            {
            case TokenKind::Func:
                decl = parse_function_decl();
                break;

            case TokenKind::Struct:
                decl = parse_struct_decl();
                break;

            case TokenKind::Enum:
                decl = parse_enum_decl();
                break;

            case TokenKind::Const:
                decl = parse_const_statement();
                break;

            case TokenKind::Static:
                decl = parse_static_statement();
                break;

            case TokenKind::Extern:
                decl = parse_extern_statement();
                break;

            default:
            {
                const Location location = source_file_.calculate_location(current_.start, current_.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    location,
                    "expected top-level declaration",
                    "start a declaration with 'func', 'struct', 'enum', 'const', 'static', or 'extern'",
                });
                skip_to_next_line();
                break;
            }
            }

            if (decl != INVALID_NODE)
            {
                arena_.add_top_level(decl);
            }
        }
    }

    NodeIndex Parser::parse_type()
    {
        const Token tok = peek();
        if (!expect(
                TokenKind::Identifier,
                ErrorCode::PARSE_EXPECTED_TYPE,
                "a type",
                "specify a type after ':' (e.g. u8, u32, addr, mmio)"))
        {
            return INVALID_NODE;
        }

        const std::string_view lexeme = source_file_.extract_source(tok.start, tok.end);

        if (lexeme == "array" && match(TokenKind::LBracket))
        {
            const NodeIndex elem_type = parse_type();
            if (elem_type == INVALID_NODE)
            {
                return INVALID_NODE;
            }

            NodeIndex size_expr = INVALID_NODE;
            if (match(TokenKind::Comma))
            {
                size_expr = parse_expression();
                if (size_expr == INVALID_NODE)
                {
                    return INVALID_NODE;
                }
            }

            const std::uint32_t end = peek().end;
            if (!expect(
                    TokenKind::RBracket,
                    ErrorCode::PARSE_UNCLOSED_DELIMITER,
                    "']'",
                    "close ']' to complete array type"))
            {
                return INVALID_NODE;
            }

            return arena_.alloc({
                .kind = NodeKind::TypeArray,
                .start = tok.start,
                .end = end,
                .binary = {
                    .lhs = elem_type,
                    .rhs = size_expr,
                },
            });
        }

        return arena_.alloc({
            .kind = NodeKind::TypeNamed,
            .start = tok.start,
            .end = tok.end,
            .unary{},
        });
    }

    NodeIndex Parser::parse_statement()
    {
        switch (peek().kind)
        {
        case TokenKind::Let:
            return parse_let_statement();

        case TokenKind::Const:
            return parse_const_statement();

        case TokenKind::If:
            return parse_if_statement();

        case TokenKind::While:
            return parse_while_statement();

        case TokenKind::Until:
            return parse_until_statement();

        case TokenKind::For:
            return parse_for_statement();

        case TokenKind::Loop:
            return parse_loop_statement();

        case TokenKind::Return:
            return parse_return_statement();

        case TokenKind::Unsafe:
            return parse_unsafe_statement();

        case TokenKind::Asm:
            return parse_asm_statement();

        case TokenKind::LBrace:
            return parse_block();

        case TokenKind::Break:
        {
            const Token break_tok = advance();
            const std::uint32_t end = peek().end;
            if (!expect(
                    TokenKind::Semicolon,
                    ErrorCode::PARSE_EXPECTED_SEMICOLON,
                    "';'",
                    "add a ';' after 'break'"))
            {
                return INVALID_NODE;
            }

            return arena_.alloc({
                .kind = NodeKind::BreakStmt,
                .start = break_tok.start,
                .end = end,
                .unary{},
            });
        }

        case TokenKind::Continue:
        {
            const Token cont_tok = advance();
            const std::uint32_t end = peek().end;
            if (!expect(
                    TokenKind::Semicolon,
                    ErrorCode::PARSE_EXPECTED_SEMICOLON,
                    "';'",
                    "add a ';' after 'continue'"))
            {
                return INVALID_NODE;
            }

            return arena_.alloc({
                .kind = NodeKind::ContinueStmt,
                .start = cont_tok.start,
                .end = end,
                .unary{},
            });
        }

        default:
        {
            const std::uint32_t start = peek().start;

            const NodeIndex expr = parse_expression();
            if (expr == INVALID_NODE)
            {
                skip_to_next_line();
                return INVALID_NODE;
            }

            const std::uint32_t end = peek().end;
            if (!expect(
                    TokenKind::Semicolon,
                    ErrorCode::PARSE_EXPECTED_SEMICOLON,
                    "';'",
                    "add a ';' here"))
            {
                return INVALID_NODE;
            }

            return arena_.alloc({
                .kind = NodeKind::ExprStmt,
                .start = start,
                .end = end,
                .unary = {
                    .operand = expr,
                },
            });
        }
        }
    }

    NodeIndex Parser::parse_block()
    {
        const std::uint32_t start = peek().start;
        if (!expect(
                TokenKind::LBrace,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "'{'",
                "place body of the block within '{}'"))
        {
            return INVALID_NODE;
        }

        std::vector<NodeIndex> stmts{};
        while (!check(TokenKind::RBrace) && !is_at_end())
        {
            const NodeIndex stmt = parse_statement();
            if (stmt != INVALID_NODE)
            {
                stmts.push_back(stmt);
            }
        }

        const std::uint32_t end = peek().end;
        if (!expect(
                TokenKind::RBrace,
                ErrorCode::PARSE_UNCLOSED_DELIMITER,
                "'}'",
                "close '}' to complete the block"))
        {
            return INVALID_NODE;
        }

        const std::uint32_t list_start = arena_.alloc_list(stmts);
        return arena_.alloc({
            .kind = NodeKind::BlockStmt,
            .start = start,
            .end = end,
            .list = {
                .list_start = list_start,
                .list_count = static_cast<std::uint32_t>(stmts.size()),
            },
        });
    }

    NodeIndex Parser::parse_let_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        const Token name = peek();
        if (!expect(
                TokenKind::Identifier,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "a variable name",
                "specify a variable name after 'let'"))
        {
            return INVALID_NODE;
        }

        NodeIndex type_node = INVALID_NODE;
        if (match(TokenKind::Colon))
        {
            type_node = parse_type();
            if (type_node == INVALID_NODE)
            {
                return INVALID_NODE;
            }
        }

        NodeIndex init_expr = INVALID_NODE;
        if (match(TokenKind::Assign))
        {
            init_expr = parse_expression();
            if (init_expr == INVALID_NODE)
            {
                return INVALID_NODE;
            }
        }

        const std::uint32_t end = peek().end;
        if (!expect(
                TokenKind::Semicolon,
                ErrorCode::PARSE_EXPECTED_SEMICOLON,
                "';'",
                "add a ';' here"))
        {
            return INVALID_NODE;
        }

        return arena_.alloc({
            .kind = NodeKind::LetStmt,
            .start = start,
            .end = end,
            .binding = {
                .name = name,
                .type_node = type_node,
                .init_expr = init_expr,
            },
        });
    }

    NodeIndex Parser::parse_const_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        const Token name = peek();
        if (!expect(
                TokenKind::Identifier,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "a constant name",
                "specify a constant name after 'const'"))
        {
            return INVALID_NODE;
        }

        NodeIndex type_node = INVALID_NODE;
        if (match(TokenKind::Colon))
        {
            type_node = parse_type();
            if (type_node == INVALID_NODE)
            {
                return INVALID_NODE;
            }
        }

        NodeIndex init_expr = INVALID_NODE;
        if (match(TokenKind::Assign))
        {
            init_expr = parse_expression();
            if (init_expr == INVALID_NODE)
            {
                return INVALID_NODE;
            }
        }

        const std::uint32_t end = peek().end;
        if (!expect(
                TokenKind::Semicolon,
                ErrorCode::PARSE_EXPECTED_SEMICOLON,
                "';'",
                "add a ';' here"))
        {
            return INVALID_NODE;
        }

        return arena_.alloc({
            .kind = NodeKind::ConstStmt,
            .start = start,
            .end = end,
            .binding = {
                .name = name,
                .type_node = type_node,
                .init_expr = init_expr,
            },
        });
    }

    NodeIndex Parser::parse_static_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        const Token name = peek();
        if (!expect(
                TokenKind::Identifier,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "a static variable name",
                "specify a variable name after 'static'"))
        {
            return INVALID_NODE;
        }

        NodeIndex type_node = INVALID_NODE;
        if (match(TokenKind::Colon))
        {
            type_node = parse_type();
            if (type_node == INVALID_NODE)
            {
                return INVALID_NODE;
            }
        }

        NodeIndex init_expr = INVALID_NODE;
        if (match(TokenKind::Assign))
        {
            init_expr = parse_expression();
            if (init_expr == INVALID_NODE)
            {
                return INVALID_NODE;
            }
        }

        const std::uint32_t end = peek().end;
        if (!expect(
                TokenKind::Semicolon,
                ErrorCode::PARSE_EXPECTED_SEMICOLON,
                "';'",
                "add a ';' here"))
        {
            return INVALID_NODE;
        }

        return arena_.alloc({
            .kind = NodeKind::StaticStmt,
            .start = start,
            .end = end,
            .binding = {
                .name = name,
                .type_node = type_node,
                .init_expr = init_expr,
            },
        });
    }

    NodeIndex Parser::parse_extern_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        if (check(TokenKind::Func))
        {
            return parse_function_decl(true, start);
        }

        const Token name = peek();
        if (!expect(
                TokenKind::Identifier,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "an extern symbol name",
                "specify a symbol name after 'extern'"))
        {
            return INVALID_NODE;
        }

        if (!expect(
                TokenKind::Colon,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "':'",
                "add ':' followed by a type after extern name"))
        {
            return INVALID_NODE;
        }

        const NodeIndex type_node = parse_type();
        if (type_node == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const std::uint32_t end = peek().end;
        if (!expect(
                TokenKind::Semicolon,
                ErrorCode::PARSE_EXPECTED_SEMICOLON,
                "';'",
                "add a ';' here"))
        {
            return INVALID_NODE;
        }

        return arena_.alloc({
            .kind = NodeKind::ExternStmt,
            .start = start,
            .end = end,
            .binding = {
                .name = name,
                .type_node = type_node,
                .init_expr = INVALID_NODE,
            },
        });
    }

    NodeIndex Parser::parse_function_decl(
        bool is_extern,
        std::optional<std::uint32_t> start)
    {
        const std::uint32_t decl_start = start.value_or(peek().start);
        advance();

        const Token name = peek();
        if (!expect(
                TokenKind::Identifier,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "a function name",
                "specify a name for the function after 'func'"))
        {
            return INVALID_NODE;
        }

        if (!expect(
                TokenKind::LParen,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "'('",
                "add '()' with optional parameter declarations"))
        {
            return INVALID_NODE;
        }

        std::vector<NodeIndex> params{};
        while (!check(TokenKind::RParen) && !is_at_end())
        {
            const std::uint32_t param_start = peek().start;
            match(TokenKind::Const);

            const Token param_name = peek();
            if (!expect(
                    TokenKind::Identifier,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    "a parameter name",
                    "specify a parameter name within parentheses"))
            {
                return INVALID_NODE;
            }

            if (!expect(
                    TokenKind::Colon,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    "':'",
                    "specify parameter type with ': Type'"))
            {
                return INVALID_NODE;
            }

            const NodeIndex param_type = parse_type();
            if (param_type == INVALID_NODE)
            {
                return INVALID_NODE;
            }

            const std::uint32_t param_end = arena_.get(param_type).end;
            const NodeIndex param = arena_.alloc({
                .kind = NodeKind::ParamDecl,
                .start = param_start,
                .end = param_end,
                .binding = {
                    .name = param_name,
                    .type_node = param_type,
                    .init_expr = INVALID_NODE,
                },
            });

            params.push_back(param);

            if (!check(TokenKind::RParen) && !match(TokenKind::Comma))
            {
                const Location location = source_file_.calculate_location(current_.start, current_.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    location,
                    "expected ',' or ')' after parameter",
                    "separate multiple parameters with ','",
                });
                return INVALID_NODE;
            }
        }

        if (!expect(
                TokenKind::RParen,
                ErrorCode::PARSE_UNCLOSED_DELIMITER,
                "')'",
                "close parentheses with ')' here"))
        {
            return INVALID_NODE;
        }

        NodeIndex return_type = INVALID_NODE;
        if (match(TokenKind::Colon))
        {
            return_type = parse_type();
            if (return_type == INVALID_NODE)
            {
                return INVALID_NODE;
            }
        }

        NodeIndex body_block = INVALID_NODE;
        std::uint32_t decl_end = 0;

        if (is_extern)
        {
            decl_end = peek().end;
            if (!expect(
                    TokenKind::Semicolon,
                    ErrorCode::PARSE_EXPECTED_SEMICOLON,
                    "';'",
                    "extern function declarations must end with ';'"))
            {
                return INVALID_NODE;
            }
        }
        else
        {
            body_block = parse_block();
            if (body_block == INVALID_NODE)
            {
                return INVALID_NODE;
            }
            decl_end = arena_.get(body_block).end;
        }

        const std::uint32_t params_start = arena_.alloc_list(params);
        const std::uint32_t params_count = static_cast<std::uint32_t>(params.size());

        return arena_.alloc({
            .kind = NodeKind::FuncDecl,
            .start = decl_start,
            .end = decl_end,
            .func_stmt = {
                .name = name,
                .params_start = params_start,
                .params_count = params_count,
                .return_type = return_type,
                .body_block = body_block,
            },
        });
    }

    NodeIndex Parser::parse_struct_decl()
    {
        const std::uint32_t start = peek().start;
        advance();

        const Token name = peek();
        if (!expect(
                TokenKind::Identifier,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "a struct name",
                "specify a name for the struct after 'struct'"))
        {
            return INVALID_NODE;
        }

        if (!expect(
                TokenKind::LBrace,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "'{'",
                "define struct fields within '{}'"))
        {
            return INVALID_NODE;
        }

        std::vector<NodeIndex> fields{};
        while (!is_at_end() && !check(TokenKind::RBrace))
        {
            const std::uint32_t field_start = peek().start;

            const Token field_name = peek();
            if (!expect(
                    TokenKind::Identifier,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    "a field name",
                    "specify a name for the field"))
            {
                return INVALID_NODE;
            }

            if (!expect(
                    TokenKind::Colon,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    "':'",
                    "specify field type with ': Type'"))
            {
                return INVALID_NODE;
            }

            const NodeIndex field_type = parse_type();
            if (field_type == INVALID_NODE)
            {
                return INVALID_NODE;
            }

            const std::uint32_t field_end = arena_.get(field_type).end;
            const NodeIndex field = arena_.alloc({
                .kind = NodeKind::FieldDecl,
                .start = field_start,
                .end = field_end,
                .binding = {
                    .name = field_name,
                    .type_node = field_type,
                    .init_expr = INVALID_NODE,
                },
            });

            fields.push_back(field);

            if (!check(TokenKind::RBrace) && !match(TokenKind::Comma))
            {
                const Location location = source_file_.calculate_location(current_.start, current_.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    location,
                    "expected ',' or '}' after struct field",
                    "separate multiple fields with ','",
                });
                return INVALID_NODE;
            }
        }

        const std::uint32_t end = peek().end;
        if (!expect(
                TokenKind::RBrace,
                ErrorCode::PARSE_UNCLOSED_DELIMITER,
                "'}'",
                "close braces with '}' here"))
        {
            return INVALID_NODE;
        }

        const std::uint32_t fields_start = arena_.alloc_list(fields);
        const std::uint32_t fields_count = static_cast<std::uint32_t>(fields.size());

        return arena_.alloc({
            .kind = NodeKind::StructDecl,
            .start = start,
            .end = end,
            .list = {
                .name = name,
                .list_start = fields_start,
                .list_count = fields_count,
            },
        });
    }

    NodeIndex Parser::parse_enum_decl()
    {
        const std::uint32_t start = peek().start;
        advance();

        const Token name = peek();
        if (!expect(
                TokenKind::Identifier,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "an enum name",
                "specify a name for the enum after 'enum'"))
        {
            return INVALID_NODE;
        }

        if (!expect(
                TokenKind::LBrace,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "'{'",
                "define enum variants within '{}'"))
        {
            return INVALID_NODE;
        }

        std::vector<NodeIndex> variants{};
        while (!is_at_end() && !check(TokenKind::RBrace))
        {
            const std::uint32_t variant_start = peek().start;

            const Token variant_name = peek();
            if (!expect(
                    TokenKind::Identifier,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    "a variant name",
                    "specify a name for the enum variant"))
            {
                return INVALID_NODE;
            }

            NodeIndex val_expr = INVALID_NODE;
            if (match(TokenKind::Assign))
            {
                val_expr = parse_expression();
                if (val_expr == INVALID_NODE)
                {
                    return INVALID_NODE;
                }
            }

            const std::uint32_t variant_end = (val_expr != INVALID_NODE) ? arena_.get(val_expr).end : variant_name.end;
            const NodeIndex variant = arena_.alloc({
                .kind = NodeKind::FieldDecl,
                .start = variant_start,
                .end = variant_end,
                .binding = {
                    .name = variant_name,
                    .type_node = INVALID_NODE,
                    .init_expr = val_expr,
                },
            });

            variants.push_back(variant);

            if (!check(TokenKind::RBrace) && !match(TokenKind::Comma))
            {
                const Location location = source_file_.calculate_location(current_.start, current_.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    location,
                    "expected ',' or '}' after enum variant",
                    "separate multiple variants with ','",
                });
                return INVALID_NODE;
            }
        }

        const std::uint32_t end = peek().end;
        if (!expect(
                TokenKind::RBrace,
                ErrorCode::PARSE_UNCLOSED_DELIMITER,
                "'}'",
                "close braces with '}' here"))
        {
            return INVALID_NODE;
        }

        const std::uint32_t variants_start = arena_.alloc_list(variants);
        const std::uint32_t variants_count = static_cast<std::uint32_t>(variants.size());

        return arena_.alloc({
            .kind = NodeKind::EnumDecl,
            .start = start,
            .end = end,
            .list = {
                .name = name,
                .list_start = variants_start,
                .list_count = variants_count,
            },
        });
    }

    NodeIndex Parser::parse_if_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        const NodeIndex cond = parse_expression();
        if (cond == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const NodeIndex then_branch = parse_block();
        if (then_branch == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        NodeIndex else_branch = INVALID_NODE;
        if (match(TokenKind::Else))
        {
            if (check(TokenKind::If))
            {
                else_branch = parse_if_statement();
            }
            else
            {
                else_branch = parse_block();
            }

            if (else_branch == INVALID_NODE)
            {
                return INVALID_NODE;
            }
        }

        const NodeIndex end_branch = (else_branch != INVALID_NODE) ? else_branch : then_branch;
        const std::uint32_t end = arena_.get(end_branch).end;

        return arena_.alloc({
            .kind = NodeKind::IfStmt,
            .start = start,
            .end = end,
            .if_stmt = {
                .cond = cond,
                .then_branch = then_branch,
                .else_branch = else_branch,
            },
        });
    }

    NodeIndex Parser::parse_while_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        const NodeIndex cond = parse_expression();
        if (cond == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const NodeIndex body = parse_block();
        if (body == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const std::uint32_t end = arena_.get(body).end;
        return arena_.alloc({
            .kind = NodeKind::WhileStmt,
            .start = start,
            .end = end,
            .binary = {
                .lhs = cond,
                .rhs = body,
            },
        });
    }

    NodeIndex Parser::parse_until_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        const NodeIndex cond = parse_expression();
        if (cond == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const NodeIndex body = parse_block();
        if (body == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const std::uint32_t end = arena_.get(body).end;
        return arena_.alloc({
            .kind = NodeKind::UntilStmt,
            .start = start,
            .end = end,
            .binary = {
                .lhs = cond,
                .rhs = body,
            },
        });
    }

    NodeIndex Parser::parse_for_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        const Token item = peek();
        if (!expect(
                TokenKind::Identifier,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "a loop variable",
                "specify a name for the loop variable here"))
        {
            return INVALID_NODE;
        }

        if (!expect(
                TokenKind::In,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "'in'",
                "add 'in' between loop variable and iteration expression"))
        {
            return INVALID_NODE;
        }

        const NodeIndex iter = parse_expression();
        if (iter == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const NodeIndex body = parse_block();
        if (body == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const std::uint32_t end = arena_.get(body).end;
        return arena_.alloc({
            .kind = NodeKind::ForStmt,
            .start = start,
            .end = end,
            .for_stmt = {
                .item_name = item,
                .iter_expr = iter,
                .body_block = body,
            },
        });
    }

    NodeIndex Parser::parse_loop_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        const NodeIndex body = parse_block();
        if (body == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const std::uint32_t end = arena_.get(body).end;
        return arena_.alloc({
            .kind = NodeKind::LoopStmt,
            .start = start,
            .end = end,
            .unary = {
                .operand = body,
            },
        });
    }

    NodeIndex Parser::parse_unsafe_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        const NodeIndex body = parse_block();
        if (body == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        const std::uint32_t end = arena_.get(body).end;
        return arena_.alloc({
            .kind = NodeKind::UnsafeStmt,
            .start = start,
            .end = end,
            .unary = {
                .operand = body,
            },
        });
    }

    NodeIndex Parser::parse_return_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        NodeIndex val = INVALID_NODE;
        if (!check(TokenKind::Semicolon))
        {
            val = parse_expression();
            if (val == INVALID_NODE)
            {
                return INVALID_NODE;
            }
        }

        const std::uint32_t end = peek().end;
        if (!expect(
                TokenKind::Semicolon,
                ErrorCode::PARSE_EXPECTED_SEMICOLON,
                "';'",
                "add a ';' after return statement"))
        {
            return INVALID_NODE;
        }

        return arena_.alloc({
            .kind = NodeKind::ReturnStmt,
            .start = start,
            .end = end,
            .unary = {
                .operand = val,
            },
        });
    }

    NodeIndex Parser::parse_asm_statement()
    {
        const std::uint32_t start = peek().start;
        advance();

        if (!expect(
                TokenKind::LParen,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "'('",
                "add asm instructions within '()' after 'asm'"))
        {
            return INVALID_NODE;
        }

        const Token asm_tok = peek();
        if (!expect(
                TokenKind::StringLiteral,
                ErrorCode::PARSE_UNEXPECTED_TOKEN,
                "a string literal",
                "add asm instructions as a string literal within '()'"))
        {
            return INVALID_NODE;
        }

        const NodeIndex str_node = arena_.alloc({
            .kind = NodeKind::StringLiteral,
            .start = asm_tok.start,
            .end = asm_tok.end,
            .unary{},
        });

        if (!expect(
                TokenKind::RParen,
                ErrorCode::PARSE_UNCLOSED_DELIMITER,
                "')'",
                "close ')' after asm string literal"))
        {
            return INVALID_NODE;
        }

        const std::uint32_t end = peek().end;
        if (!expect(
                TokenKind::Semicolon,
                ErrorCode::PARSE_EXPECTED_SEMICOLON,
                "';'",
                "add a ';' here"))
        {
            return INVALID_NODE;
        }

        return arena_.alloc({
            .kind = NodeKind::AsmStmt,
            .start = start,
            .end = end,
            .unary = {
                .operand = str_node,
            },
        });
    }

    NodeIndex Parser::parse_postfix(NodeIndex lhs)
    {
        while (!is_at_end())
        {
            if (match(TokenKind::LParen))
            {
                std::vector<NodeIndex> args{};
                while (!is_at_end() && !check(TokenKind::RParen))
                {
                    const NodeIndex arg = parse_expression();
                    if (arg == INVALID_NODE)
                    {
                        return INVALID_NODE;
                    }
                    args.push_back(arg);

                    if (!check(TokenKind::RParen) && !match(TokenKind::Comma))
                    {
                        const Location location = source_file_.calculate_location(current_.start, current_.end);
                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::PARSE_UNEXPECTED_TOKEN,
                            location,
                            "expected ',' or ')' after argument",
                            "separate function arguments with ','",
                        });
                        return INVALID_NODE;
                    }
                }

                const std::uint32_t end = peek().end;
                if (!expect(
                        TokenKind::RParen,
                        ErrorCode::PARSE_UNCLOSED_DELIMITER,
                        "')'",
                        "close ')' after arguments"))
                {
                    return INVALID_NODE;
                }

                const std::uint32_t args_start = arena_.alloc_list(args);
                const std::uint32_t args_count = static_cast<std::uint32_t>(args.size());

                lhs = arena_.alloc({
                    .kind = NodeKind::CallExpr,
                    .start = arena_.get(lhs).start,
                    .end = end,
                    .list = {
                        .list_start = args_start,
                        .list_count = args_count,
                        .extra_node = lhs,
                    },
                });
            }
            else if (match(TokenKind::LBracket))
            {
                const NodeIndex idx = parse_expression();
                if (idx == INVALID_NODE)
                {
                    return INVALID_NODE;
                }

                const std::uint32_t end = peek().end;
                if (!expect(
                        TokenKind::RBracket,
                        ErrorCode::PARSE_UNCLOSED_DELIMITER,
                        "']'",
                        "close ']' after index expression"))
                {
                    return INVALID_NODE;
                }

                lhs = arena_.alloc({
                    .kind = NodeKind::IndexExpr,
                    .start = arena_.get(lhs).start,
                    .end = end,
                    .binary = {
                        .lhs = lhs,
                        .rhs = idx,
                    },
                });
            }
            else if (match(TokenKind::Dot))
            {
                const Token member = peek();
                if (!expect(
                        TokenKind::Identifier,
                        ErrorCode::PARSE_UNEXPECTED_TOKEN,
                        "a member name",
                        "specify a name for the member after '.'"))
                {
                    return INVALID_NODE;
                }

                lhs = arena_.alloc({
                    .kind = NodeKind::FieldAccessExpr,
                    .start = arena_.get(lhs).start,
                    .end = member.end,
                    .member = {
                        .member_name = member,
                        .target = lhs,
                    },
                });
            }
            else if (check(TokenKind::PlusPlus) || check(TokenKind::MinusMinus))
            {
                const Token tok = advance();

                lhs = arena_.alloc({
                    .kind = NodeKind::UnaryExpr,
                    .start = arena_.get(lhs).start,
                    .end = tok.end,
                    .unary = {
                        .operand = lhs,
                        .op = tok.kind,
                    },
                });
            }
            else
            {
                break;
            }
        }

        return lhs;
    }

    NodeIndex Parser::parse_expression(int min_binding_power)
    {
        NodeIndex lhs = INVALID_NODE;

        switch (peek().kind)
        {
        case TokenKind::IntLiteral:
        {
            const Token int_tok = advance();
            lhs = arena_.alloc({
                .kind = NodeKind::IntLiteral,
                .start = int_tok.start,
                .end = int_tok.end,
                .unary{},
            });
            break;
        }

        case TokenKind::StringLiteral:
        {
            const Token str_tok = advance();
            lhs = arena_.alloc({
                .kind = NodeKind::StringLiteral,
                .start = str_tok.start,
                .end = str_tok.end,
                .unary{},
            });
            break;
        }

        case TokenKind::CharLiteral:
        {
            const Token char_tok = advance();
            lhs = arena_.alloc({
                .kind = NodeKind::CharLiteral,
                .start = char_tok.start,
                .end = char_tok.end,
                .unary{},
            });
            break;
        }

        case TokenKind::True:
        case TokenKind::False:
        {
            const Token bool_tok = advance();
            lhs = arena_.alloc({
                .kind = NodeKind::BoolLiteral,
                .start = bool_tok.start,
                .end = bool_tok.end,
                .unary{},
            });
            break;
        }

        case TokenKind::Null:
        {
            const Token null_tok = advance();
            lhs = arena_.alloc({
                .kind = NodeKind::NullLiteral,
                .start = null_tok.start,
                .end = null_tok.end,
                .unary{},
            });
            break;
        }

        case TokenKind::Identifier:
        {
            const Token ident_tok = advance();
            lhs = arena_.alloc({
                .kind = NodeKind::Identifier,
                .start = ident_tok.start,
                .end = ident_tok.end,
                .unary{},
            });
            break;
        }

        case TokenKind::LParen:
        {
            advance();
            lhs = parse_expression(0);
            if (lhs == INVALID_NODE)
            {
                return INVALID_NODE;
            }

            if (!expect(
                    TokenKind::RParen,
                    ErrorCode::PARSE_UNCLOSED_DELIMITER,
                    "')'",
                    "close ')' after expression"))
            {
                return INVALID_NODE;
            }
            break;
        }

        case TokenKind::Sizeof:
        {
            const std::uint32_t start = advance().start;
            if (!expect(
                    TokenKind::LParen,
                    ErrorCode::PARSE_UNEXPECTED_TOKEN,
                    "'('",
                    "specify target type within '()'"))
            {
                return INVALID_NODE;
            }

            const NodeIndex target_type = parse_type();
            if (target_type == INVALID_NODE)
            {
                return INVALID_NODE;
            }

            const std::uint32_t end = peek().end;
            if (!expect(
                    TokenKind::RParen,
                    ErrorCode::PARSE_UNCLOSED_DELIMITER,
                    "')'",
                    "close ')' after target type"))
            {
                return INVALID_NODE;
            }

            lhs = arena_.alloc({
                .kind = NodeKind::SizeofExpr,
                .start = start,
                .end = end,
                .unary = {
                    .operand = target_type,
                },
            });
            break;
        }

        case TokenKind::Plus:
        case TokenKind::Minus:
        case TokenKind::Bang:
        case TokenKind::Tilde:
        case TokenKind::PlusPlus:
        case TokenKind::MinusMinus:
        {
            const Token op = advance();
            const NodeIndex operand = parse_expression(25);
            if (operand == INVALID_NODE)
            {
                return INVALID_NODE;
            }

            lhs = arena_.alloc({
                .kind = NodeKind::UnaryExpr,
                .start = op.start,
                .end = arena_.get(operand).end,
                .unary = {
                    .operand = operand,
                    .op = op.kind,
                },
            });
            break;
        }

        default:
        {
            const Location location = source_file_.calculate_location(current_.start, current_.end);
            diagnostics_.report({
                ErrorSeverity::ERROR,
                ErrorCode::PARSE_EXPECTED_EXPRESSION,
                location,
                "expected an expression",
                "supply an expression here",
            });
            return INVALID_NODE;
        }
        }

        lhs = parse_postfix(lhs);
        if (lhs == INVALID_NODE)
        {
            return INVALID_NODE;
        }

        while (!is_at_end())
        {
            const auto bp = get_binding_power(peek().kind);
            if (!bp || bp->first < min_binding_power)
            {
                break;
            }

            if (match(TokenKind::As))
            {
                const NodeIndex target_type = parse_type();
                if (target_type == INVALID_NODE)
                {
                    return INVALID_NODE;
                }

                lhs = arena_.alloc({
                    .kind = NodeKind::CastExpr,
                    .start = arena_.get(lhs).start,
                    .end = arena_.get(target_type).end,
                    .binary = {
                        .lhs = lhs,
                        .rhs = target_type,
                        .op = TokenKind::As,
                    },
                });
                continue;
            }

            const Token op = advance();
            const NodeIndex rhs = parse_expression(bp->second);
            if (rhs == INVALID_NODE)
            {
                return INVALID_NODE;
            }

            lhs = arena_.alloc({
                .kind = assign_or_binary(op.kind),
                .start = arena_.get(lhs).start,
                .end = arena_.get(rhs).end,
                .binary = {
                    .lhs = lhs,
                    .rhs = rhs,
                    .op = op.kind,
                },
            });
        }

        return lhs;
    }

} // namespace noralite::compiler
