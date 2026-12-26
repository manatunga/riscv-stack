#include <charconv>
#include <format>
#include <string_view>

#include "analyzer.hpp"

namespace noralite::compiler
{
    namespace
    {
        /// @brief Formats a canonical TypeId into a human-readable type name for diagnostics.
        /// @param types Canonical TypeTable used to inspect compound array element types and lengths.
        /// @param type TypeId to format.
        /// @return Human-readable type string (e.g., "u32", "mmio", or "array[u8, 16]").
        std::string type_id_to_name(const TypeTable &types, const TypeId type)
        {
            const Type &t = types.get(type);
            switch (t.kind)
            {
            case TypeKind::Void:
                return "void";

            case TypeKind::Bool:
                return "bool";

            case TypeKind::Char:
                return "char";

            case TypeKind::String:
                return "string";

            case TypeKind::U8:
                return "u8";

            case TypeKind::U16:
                return "u16";

            case TypeKind::U32:
                return "u32";

            case TypeKind::I8:
                return "i8";

            case TypeKind::I16:
                return "i16";

            case TypeKind::I32:
                return "i32";

            case TypeKind::Addr:
                return "addr";

            case TypeKind::Mmio:
                return "mmio";

            case TypeKind::Array:
            {
                const std::string elem_name = type_id_to_name(types, t.elem_type);
                if (t.has_array_len)
                {
                    return std::format("array[{}, {}]", elem_name, t.array_len);
                }

                return std::format("array[{}]", elem_name);
            }

            default:
                return "UNKNOWN";
            }
        }
    } // namespace

    Analyzer::Analyzer(
        const AstArena &arena,
        const SourceFile &source_file,
        Diagnostics &diagnostics)
        : arena_(arena), source_file_(source_file), diagnostics_(diagnostics) {}

    bool Analyzer::analyze()
    {
        node_symbols_.assign(arena_.size(), INVALID_SYMBOL);
        node_types_.assign(arena_.size(), INVALID_TYPE);

        collect_top_level();
        analyze_top_level_bodies();

        return !diagnostics_.has_errors();
    }

    const TypeTable &Analyzer::types() const noexcept
    {
        return types_;
    }

    const SymbolTable &Analyzer::symbols() const noexcept
    {
        return symbols_;
    }

    SymbolId Analyzer::node_symbol(NodeIndex index) const noexcept
    {
        if (index >= node_symbols_.size())
        {
            return INVALID_SYMBOL;
        }

        return node_symbols_[index];
    }

    TypeId Analyzer::node_type(NodeIndex index) const noexcept
    {
        if (index >= node_types_.size())
        {
            return INVALID_TYPE;
        }

        return node_types_[index];
    }

    std::optional<std::uint32_t> Analyzer::evaluate_const_uint(NodeIndex expr_node)
    {
        if (expr_node == INVALID_NODE)
        {
            return std::nullopt;
        }

        std::uint32_t value = 0;

        const AstNode &node = arena_.get(expr_node);
        if (node.kind == NodeKind::IntLiteral)
        {
            std::string_view text = source_file_.extract_source(node.start, node.end);

            int base = 10;
            if (text.size() > 2 && text.starts_with('0'))
            {
                if (text[1] == 'x' || text[1] == 'X')
                {
                    base = 16;
                    text.remove_prefix(2);
                }
                else if (text[1] == 'b' || text[1] == 'B')
                {
                    base = 2;
                    text.remove_prefix(2);
                }
            }

            std::string digits;
            for (char c : text)
            {
                if (c != '_')
                {
                    digits.push_back(c);
                }
            }

            auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), value, base);
            if (ec == std::errc{} && ptr == digits.data() + digits.size())
            {
                return value;
            }
        }
        else if (node.kind == NodeKind::Identifier)
        {
            std::string_view name = source_file_.extract_source(node.start, node.end);

            const SymbolId id = symbols_.lookup(name);
            if (id != INVALID_SYMBOL)
            {
                const Symbol &sym = symbols_.get_symbol(id);
                if (sym.kind == SymbolKind::Const && sym.const_value.has_value())
                {
                    return sym.const_value;
                }
            }
        }

        return std::nullopt;
    }

    TypeId Analyzer::resolve_type_node(NodeIndex type_node)
    {
        if (type_node == INVALID_NODE)
        {
            return types_.void_type();
        }

        const AstNode &node = arena_.get(type_node);
        switch (node.kind)
        {
        case NodeKind::TypeNamed:
        {
            std::string_view name = source_file_.extract_source(node.start, node.end);
            if (name == "void")
            {
                return types_.void_type();
            }
            if (name == "bool")
            {
                return types_.bool_type();
            }
            if (name == "char")
            {
                return types_.char_type();
            }
            if (name == "string")
            {
                return types_.string_type();
            }
            if (name == "u8")
            {
                return types_.u8();
            }
            if (name == "u16")
            {
                return types_.u16();
            }
            if (name == "u32")
            {
                return types_.u32();
            }
            if (name == "i8")
            {
                return types_.i8();
            }
            if (name == "i16")
            {
                return types_.i16();
            }
            if (name == "i32")
            {
                return types_.i32();
            }
            if (name == "addr")
            {
                return types_.addr();
            }
            if (name == "mmio")
            {
                return types_.mmio();
            }

            Location location = source_file_.calculate_location(node.start, node.end);
            diagnostics_.report({
                ErrorSeverity::ERROR,
                ErrorCode::SEMA_UNKNOWN_TYPE,
                location,
                std::format("unknown type name '{}'", name),
                "valid built-in types include u8..u32, i8..i32, bool, char, addr, mmio, and array[T, N]",
            });

            return INVALID_TYPE;
        }

        case NodeKind::TypeArray:
        {
            const TypeId array_type = resolve_type_node(node.binary.lhs);
            if (array_type == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            if (node.binary.rhs == INVALID_NODE)
            {
                return types_.intern_array(array_type, std::nullopt);
            }

            const auto len = evaluate_const_uint(node.binary.rhs);
            if (!len.has_value())
            {
                Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_CONST_EVAL_FAILED,
                    location,
                    "array length must be a compile-time constant",
                    "use an unsigned integer literal",
                });
                return INVALID_TYPE;
            }

            return types_.intern_array(array_type, len);
        }

        default:
            Location location = source_file_.calculate_location(node.start, node.end);
            std::string_view bad_type = source_file_.extract_source(node.start, node.end);
            diagnostics_.report({
                ErrorSeverity::ERROR,
                ErrorCode::SEMA_UNKNOWN_TYPE,
                location,
                std::format("unknown type name '{}'", bad_type),
                "valid built-in types include u8..u32, i8..i32, bool, char, addr, mmio, and array[T, N]",
            });
            return INVALID_TYPE;
        }
    }

    void Analyzer::collect_top_level()
    {
        for (NodeIndex decl_idx : arena_.top_level_decls())
        {
            const AstNode &node = arena_.get(decl_idx);
            switch (node.kind)
            {
            case NodeKind::FuncDecl:
            {
                std::string_view func_name = source_file_.extract_source(node.func_stmt.name.start, node.func_stmt.name.end);
                std::vector<TypeId> param_type_ids{};

                std::span<const NodeIndex> child_nodes = arena_.get_list(node.func_stmt.params_start, node.func_stmt.params_count);
                for (const NodeIndex child_id : child_nodes)
                {
                    NodeIndex type_idx = arena_.get(child_id).binding.type_node;
                    if (arena_.get(child_id).kind == NodeKind::ParamDecl)
                    {
                        TypeId type_id = resolve_type_node(type_idx);
                        param_type_ids.push_back(type_id);
                    }
                }

                std::uint32_t param_start = symbols_.add_param_types(param_type_ids);
                std::uint16_t param_count = static_cast<std::uint16_t>(param_type_ids.size());

                TypeId ret_type = resolve_type_node(node.func_stmt.return_type);

                std::optional<SymbolId> sym_id = symbols_.declare({
                    .name = func_name,
                    .type = ret_type,
                    .param_start = param_start,
                    .param_count = param_count,
                    .kind = SymbolKind::Func,
                });
                if (sym_id == std::nullopt)
                {
                    Location location = source_file_.calculate_location(node.func_stmt.name.start, node.func_stmt.name.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_DUPLICATE_SYMBOL,
                        location,
                        std::format("redeclaration of '{}' in the same scope", func_name),
                        std::format("rename '{}' or shadow it inside an inner block", func_name),
                    });
                    continue;
                }

                node_symbols_[decl_idx] = *sym_id;
                node_types_[decl_idx] = ret_type;

                break;
            }

            case NodeKind::ConstStmt:
            {
                std::string_view name = source_file_.extract_source(node.binding.name.start, node.binding.name.end);
                if (node.binding.type_node == INVALID_NODE)
                {
                    Location location = source_file_.calculate_location(node.binding.name.start, node.binding.name.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::PARSE_EXPECTED_TYPE,
                        location,
                        "expected a type",
                        "for a const value, specify a type",
                    });
                    continue;
                }

                TypeId declared_type = resolve_type_node(node.binding.type_node);
                if (declared_type == INVALID_TYPE)
                {
                    continue;
                }

                std::optional<std::uint32_t> const_value = evaluate_const_uint(node.binding.init_expr);
                std::optional<SymbolId> sym_id = symbols_.declare({
                    .name = name,
                    .type = declared_type,
                    .const_value = const_value,
                    .kind = SymbolKind::Const,
                });
                if (sym_id == std::nullopt)
                {
                    Location location = source_file_.calculate_location(node.binding.name.start, node.binding.name.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_DUPLICATE_SYMBOL,
                        location,
                        std::format("redeclaration of '{}' in the same scope", name),
                        std::format("rename '{}' or shadow it inside an inner block", name),
                    });
                    continue;
                }

                node_symbols_[decl_idx] = *sym_id;
                node_types_[decl_idx] = declared_type;

                break;
            }

            case NodeKind::StaticStmt:
            case NodeKind::ExternStmt:
            {
                std::string_view name = source_file_.extract_source(node.binding.name.start, node.binding.name.end);
                if (node.binding.type_node == INVALID_NODE)
                {
                    Location location = source_file_.calculate_location(node.binding.name.start, node.binding.name.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::PARSE_EXPECTED_TYPE,
                        location,
                        std::format("missing type annotation for '{}'", name),
                        "specify an explicit type (e.g., ': u32' or ': mmio')",
                    });
                    continue;
                }

                TypeId declared_type = resolve_type_node(node.binding.type_node);
                if (declared_type == INVALID_TYPE)
                {
                    continue;
                }

                std::optional<SymbolId> sym_id = symbols_.declare({
                    .name = name,
                    .type = declared_type,
                    .kind = SymbolKind::Var,
                });
                if (sym_id == std::nullopt)
                {
                    Location location = source_file_.calculate_location(node.binding.name.start, node.binding.name.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_DUPLICATE_SYMBOL,
                        location,
                        std::format("redeclaration of '{}' in the same scope", name),
                        std::format("rename '{}' or shadow it inside an inner block", name),
                    });
                    continue;
                }

                node_symbols_[decl_idx] = *sym_id;
                node_types_[decl_idx] = declared_type;

                break;
            }

            default:
                continue;
            }
        }
    }

    void Analyzer::analyze_top_level_bodies()
    {
        for (NodeIndex decl_idx : arena_.top_level_decls())
        {
            const AstNode &node = arena_.get(decl_idx);
            switch (node.kind)
            {
            case NodeKind::ConstStmt:
            case NodeKind::StaticStmt:
            {
                if (node.binding.init_expr != INVALID_NODE)
                {
                    TypeId declared_type = node_types_[decl_idx];
                    if (declared_type == INVALID_TYPE)
                    {
                        continue;
                    }

                    TypeId init_type = analyze_expr(node.binding.init_expr, declared_type);
                    if (init_type != INVALID_TYPE && init_type != declared_type)
                    {
                        AstNode init_node = arena_.get(node.binding.init_expr);
                        Location location = source_file_.calculate_location(init_node.start, init_node.end);

                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_TYPE_MISMATCH,
                            location,
                            std::format("type mismatch: expected '{}', found '{}'", type_id_to_name(types_, declared_type), type_id_to_name(types_, init_type)),
                            "use an explicit 'as' cast if a type conversion is intended",
                        });
                    }
                }
                continue;
            }

            case NodeKind::FuncDecl:
            {
                if (node_symbols_[decl_idx] == INVALID_SYMBOL)
                {
                    continue;
                }

                current_return_type_ = node_types_[decl_idx];
                static_cast<void>(symbols_.enter_scope());

                std::span<const NodeIndex> params = arena_.get_list(node.func_stmt.params_start, node.func_stmt.params_count);

                int i = 0;
                for (const NodeIndex param : params)
                {
                    AstNode param_node = arena_.get(param);
                    std::string_view param_name = source_file_.extract_source(param_node.binding.name.start, param_node.binding.name.end);
                    TypeId param_type = symbols_.get_param_types(node_symbols_[decl_idx])[i];

                    std::optional<SymbolId> sym_id = symbols_.declare({
                        .name = param_name,
                        .type = param_type,
                        .kind = SymbolKind::Param,
                    });
                    if (sym_id == std::nullopt)
                    {
                        Location location = source_file_.calculate_location(param_node.binding.name.start, param_node.binding.name.end);
                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_DUPLICATE_SYMBOL,
                            location,
                            std::format("redeclaration of '{}' in the same scope", param_name),
                            std::format("rename '{}' or shadow it inside an inner block", param_name),
                        });

                        i++;
                        continue;
                    }

                    node_symbols_[param] = *sym_id;
                    node_types_[param] = param_type;

                    i++;
                    continue;
                }

                analyze_stmt(node.func_stmt.body_block);
                symbols_.exit_scope();
                if (current_return_type_ != types_.void_type() && !stmt_always_returns(node.func_stmt.body_block))
                {
                    std::string_view func_name = source_file_.extract_source(node.func_stmt.name.start, node.func_stmt.name.end);

                    Location location = source_file_.calculate_location(node.func_stmt.name.start, node.func_stmt.name.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_MISSING_RETURN,
                        location,
                        std::format("function '{}' with return type '{}' may exit without returning a value", func_name, type_id_to_name(types_, current_return_type_)),
                        "ensure every branch ends with a 'return' statement",
                    });
                }

                break;
            }

            default:
                continue;
            }
        }
    }

    void Analyzer::analyze_stmt(NodeIndex stmt_node)
    {
        const AstNode &node = arena_.get(stmt_node);
        switch (node.kind)
        {
        case NodeKind::BlockStmt:
        {
            static_cast<void>(symbols_.enter_scope());

            bool saw_terminator = false;
            std::span<const NodeIndex> children = arena_.get_list(node.list.list_start, node.list.list_count);
            for (const NodeIndex child : children)
            {
                AstNode child_node = arena_.get(child);
                if (saw_terminator)
                {
                    Location location = source_file_.calculate_location(child_node.start, child_node.end);
                    diagnostics_.report({
                        ErrorSeverity::WARNING,
                        ErrorCode::WARN_UNREACHABLE_CODE,
                        location,
                        "unreachable code detected after control-flow exit",
                        "remove dead statements following 'return', 'break' or 'continue'",
                    });
                    continue;
                }

                analyze_stmt(child);
                if (stmt_always_returns(child) || child_node.kind == NodeKind::BreakStmt || child_node.kind == NodeKind::ContinueStmt)
                {
                    saw_terminator = true;
                }
                continue;
            }

            symbols_.exit_scope();
            break;
        }

        case NodeKind::LetStmt:
        case NodeKind::ConstStmt:
        {
            std::string_view name = source_file_.extract_source(node.binding.name.start, node.binding.name.end);
            TypeId declared_type = INVALID_TYPE;

            if (node.binding.type_node != INVALID_NODE)
            {
                declared_type = resolve_type_node(node.binding.type_node);
                if (node.binding.init_expr != INVALID_NODE)
                {
                    TypeId init_type = analyze_expr(node.binding.init_expr, declared_type);
                    if (init_type != INVALID_TYPE && declared_type != INVALID_TYPE && init_type != declared_type)
                    {
                        AstNode init_node = arena_.get(node.binding.init_expr);
                        Location location = source_file_.calculate_location(init_node.start, init_node.end);

                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_TYPE_MISMATCH,
                            location,
                            std::format("type mismatch: expected '{}', found '{}'", type_id_to_name(types_, declared_type), type_id_to_name(types_, init_type)),
                            "use an explicit 'as' cast if a type conversion is intended",
                        });
                        break;
                    }
                }
            }
            else
            {
                if (node.binding.init_expr != INVALID_NODE)
                {
                    declared_type = analyze_expr(node.binding.init_expr);
                    if (declared_type == types_.void_type())
                    {
                        AstNode init_node = arena_.get(node.binding.init_expr);
                        Location location = source_file_.calculate_location(init_node.start, init_node.end);

                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_TYPE_MISMATCH,
                            location,
                            "type mismatch: cannot infer 'void' type to implicitly initialized values",
                            "only non-void values can be implicitly initialised for type inference",
                        });
                        break;
                    }
                }
                else
                {
                    Location location = source_file_.calculate_location(node.binding.name.start, node.binding.name.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::PARSE_EXPECTED_TYPE,
                        location,
                        std::format("missing type annotation for '{}'", name),
                        "specify an explicit type (e.g., ': u32' or ': mmio')",
                    });
                    break;
                }
            }

            std::optional<SymbolId> sym_id = std::nullopt;
            if (node.kind == NodeKind::ConstStmt)
            {
                std::optional<std::uint32_t> const_value = evaluate_const_uint(node.binding.init_expr);
                sym_id = symbols_.declare({
                    .name = name,
                    .type = declared_type,
                    .const_value = const_value,
                    .kind = SymbolKind::Const,
                });
            }
            else
            {
                sym_id = symbols_.declare({
                    .name = name,
                    .type = declared_type,
                    .kind = SymbolKind::Var,
                });
            }

            if (sym_id == std::nullopt)
            {
                Location location = source_file_.calculate_location(node.binding.name.start, node.binding.name.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_DUPLICATE_SYMBOL,
                    location,
                    std::format("redeclaration of '{}' in the same scope", name),
                    std::format("rename '{}' or shadow it inside an inner block", name),
                });
                break;
            }

            node_symbols_[stmt_node] = *sym_id;
            node_types_[stmt_node] = declared_type;

            break;
        }

        case NodeKind::ExprStmt:
            static_cast<void>(analyze_expr(node.unary.operand));
            break;

        case NodeKind::ReturnStmt:
        {
            if (node.unary.operand == INVALID_NODE)
            {
                if (current_return_type_ != types_.void_type())
                {
                    Location location = source_file_.calculate_location(node.start, node.end);

                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format("non-void function must return a value of type '{}'", type_id_to_name(types_, current_return_type_)),
                        std::format("ensure return type is '{}' or change the type accordingly", type_id_to_name(types_, current_return_type_)),
                    });
                }
                break;
            }

            TypeId val_type = analyze_expr(node.unary.operand, current_return_type_);
            if (current_return_type_ == types_.void_type())
            {
                AstNode operand_node = arena_.get(node.unary.operand);
                Location location = source_file_.calculate_location(operand_node.start, operand_node.end);

                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    "void function cannot return a value",
                    "remove the expression after 'return'",
                });
            }
            else if (val_type != INVALID_TYPE && val_type != current_return_type_)
            {
                AstNode operand_node = arena_.get(node.unary.operand);
                Location location = source_file_.calculate_location(operand_node.start, operand_node.end);

                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format("type mismatch: expected '{}', found '{}'", type_id_to_name(types_, current_return_type_), type_id_to_name(types_, val_type)),
                    "use an explicit 'as' cast if a type conversion is intended",
                });
            }

            break;
        }

        case NodeKind::IfStmt:
        {
            TypeId cond_type = analyze_expr(node.if_stmt.cond, types_.bool_type());
            if (cond_type != INVALID_TYPE && cond_type != types_.bool_type())
            {
                AstNode cond_node = arena_.get(node.if_stmt.cond);
                Location location = source_file_.calculate_location(cond_node.start, cond_node.end);

                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format("condition must be of type 'bool', found '{}'", type_id_to_name(types_, cond_type)),
                    "ensure condition resolves to either 'true' or 'false'",
                });
            }

            analyze_stmt(node.if_stmt.then_branch);
            if (node.if_stmt.else_branch != INVALID_NODE)
            {
                analyze_stmt(node.if_stmt.else_branch);
            }

            break;
        }

        case NodeKind::ForStmt:
        {
            const TypeId iter_type = analyze_expr(node.for_stmt.iter_expr);
            if (iter_type == INVALID_TYPE)
            {
                break;
            }

            if (types_.get(iter_type).kind != TypeKind::Array)
            {
                const AstNode &iter_node = arena_.get(node.for_stmt.iter_expr);
                Location location = source_file_.calculate_location(iter_node.start, iter_node.end);

                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format("iterator must be of type 'array', found '{}'", type_id_to_name(types_, iter_type)),
                    "use a valid iterator expression that goes through an array (i.e., for item in items)",
                });
                break;
            }

            const TypeId elem_type = types_.get(iter_type).elem_type;
            std::string_view item_name = source_file_.extract_source(node.for_stmt.item_name.start, node.for_stmt.item_name.end);

            static_cast<void>(symbols_.enter_scope());

            std::optional<SymbolId> sym_id = symbols_.declare({
                .name = item_name,
                .type = elem_type,
                .kind = SymbolKind::Var,
            });
            if (sym_id == std::nullopt)
            {
                Location location = source_file_.calculate_location(node.for_stmt.item_name.start, node.for_stmt.item_name.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_DUPLICATE_SYMBOL,
                    location,
                    std::format("redeclaration of '{}' in the same scope", item_name),
                    std::format("rename '{}' or shadow it inside an inner block", item_name),
                });
                symbols_.exit_scope();
                break;
            }

            node_symbols_[stmt_node] = *sym_id;
            node_types_[stmt_node] = elem_type;

            ++loop_depth_;
            analyze_stmt(node.for_stmt.body_block);
            --loop_depth_;

            symbols_.exit_scope();
            break;
        }

        case NodeKind::WhileStmt:
        case NodeKind::UntilStmt:
        case NodeKind::LoopStmt:
        {
            if (node.kind != NodeKind::LoopStmt)
            {
                TypeId cond_type = analyze_expr(node.binary.lhs, types_.bool_type());
                if (cond_type != INVALID_TYPE && cond_type != types_.bool_type())
                {
                    AstNode cond_node = arena_.get(node.binary.lhs);
                    Location location = source_file_.calculate_location(cond_node.start, cond_node.end);

                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format("condition must be of type 'bool', found '{}'", type_id_to_name(types_, cond_type)),
                        "ensure condition resolves to either 'true' or 'false'",
                    });
                }
            }

            ++loop_depth_;
            if (node.kind == NodeKind::LoopStmt)
            {
                analyze_stmt(node.unary.operand);
            }
            else
            {
                analyze_stmt(node.binary.rhs);
            }
            --loop_depth_;

            break;
        }

        case NodeKind::BreakStmt:
        case NodeKind::ContinueStmt:
            if (loop_depth_ == 0)
            {
                Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_INVALID_CONTROL_FLOW,
                    location,
                    std::format("'{}' statement cannot be used outside of a loop", node.kind == NodeKind::BreakStmt ? "break" : "continue"),
                    "ensure it is used within a loop, otherwise discard it (or 'return' if within a function)",
                });
            }
            break;

        case NodeKind::UnsafeStmt:
            ++unsafe_depth_;
            analyze_stmt(node.unary.operand);
            --unsafe_depth_;

            break;

        case NodeKind::AsmStmt:
            if (unsafe_depth_ == 0)
            {
                Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_UNSAFE_REQUIRED,
                    location,
                    "'asm' block requires an enclosing 'unsafe' block",
                    "wrap the inline assembly in 'unsafe { ... }'",
                });
            }
            break;

        default:
            break;
        }
    }

    bool Analyzer::check_lvalue(NodeIndex expr_node) const noexcept
    {
        if (expr_node == INVALID_NODE)
        {
            return false;
        }

        const AstNode &node = arena_.get(expr_node);
        switch (node.kind)
        {
        case NodeKind::Identifier:
            return node_symbol(expr_node) != INVALID_SYMBOL;

        case NodeKind::IndexExpr:
            return check_lvalue(node.binary.lhs);

        case NodeKind::FieldAccessExpr:
            return check_lvalue(node.member.target);

        default:
            return false;
        }
    }

    bool Analyzer::stmt_always_returns(NodeIndex stmt_node) const noexcept
    {
        if (stmt_node == INVALID_NODE)
        {
            return false;
        }

        const AstNode &node = arena_.get(stmt_node);
        switch (node.kind)
        {
        case NodeKind::ReturnStmt:
            return true;

        case NodeKind::UnsafeStmt:
            return stmt_always_returns(node.unary.operand);

        case NodeKind::IfStmt:
            return node.if_stmt.else_branch != INVALID_NODE &&
                   stmt_always_returns(node.if_stmt.then_branch) &&
                   stmt_always_returns(node.if_stmt.else_branch);

        case NodeKind::BlockStmt:
        {
            const std::span<const NodeIndex> children = arena_.get_list(node.list.list_start, node.list.list_count);
            for (const NodeIndex child : children)
            {
                if (stmt_always_returns(child))
                {
                    return true;
                }
                if (arena_.get(child).kind == NodeKind::BreakStmt || arena_.get(child).kind == NodeKind::ContinueStmt)
                {
                    return false;
                }
            }

            return false;
        }

        default:
            return false;
        }
    }

    TypeId Analyzer::analyze_expr(NodeIndex expr_node, TypeId expected_type)
    {
        if (expr_node == INVALID_NODE)
        {
            return INVALID_TYPE;
        }

        const AstNode &node = arena_.get(expr_node);
        TypeId result = INVALID_TYPE;

        switch (node.kind)
        {
        case NodeKind::IntLiteral:
        {
            if (types_.is_integer(expected_type) || types_.is_address(expected_type))
            {
                result = expected_type;
            }
            else
            {
                result = types_.i32();
            }

            const std::optional<std::uint32_t> const_value = evaluate_const_uint(expr_node);
            if (!const_value.has_value() ||
                (result == types_.i32() && *const_value > static_cast<std::uint32_t>(INT32_MAX)))
            {
                const Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format(
                        "integer literal '{}' overflows target type '{}'",
                        source_file_.extract_source(node.start, node.end),
                        type_id_to_name(types_, result)),
                    "use a wider integer type such as 'u32' or 'i32'",
                });
                return INVALID_TYPE;
            }

            break;
        }

        case NodeKind::BoolLiteral:
            result = types_.bool_type();
            break;

        case NodeKind::CharLiteral:
            result = types_.char_type();
            break;

        case NodeKind::StringLiteral:
            result = types_.string_type();
            break;

        case NodeKind::NullLiteral:
            result = types_.is_address(expected_type) ? expected_type : types_.addr();
            break;

        case NodeKind::Identifier:
        {
            const std::string_view name = source_file_.extract_source(node.start, node.end);
            const SymbolId sym_id = symbols_.lookup(name);
            if (sym_id == INVALID_SYMBOL)
            {
                const Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_UNDEFINED_SYMBOL,
                    location,
                    std::format("use of undeclared identifier '{}'", name),
                    std::format("declare '{}' with 'let' or 'const' before use", name),
                });
                return INVALID_TYPE;
            }

            const Symbol &sym = symbols_.get_symbol(sym_id);
            if (sym.kind == SymbolKind::Func)
            {
                const Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format("function '{}' cannot be used as a value without calling it", name),
                    std::format("call the function using '{}(...)'", name),
                });
                return INVALID_TYPE;
            }

            node_symbols_[expr_node] = sym_id;
            result = sym.type;
            break;
        }

        case NodeKind::UnaryExpr:
        {
            const TypeId op_type = analyze_expr(node.unary.operand, expected_type);
            if (op_type == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            switch (node.unary.op)
            {
            case TokenKind::Bang:
                if (op_type != types_.bool_type())
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format("invalid operand type '{}' for unary operator '!'", type_id_to_name(types_, op_type)),
                        "logical negation requires a 'bool' operand",
                    });
                    return INVALID_TYPE;
                }
                result = types_.bool_type();
                break;

            case TokenKind::Minus:
                if (!types_.is_signed(op_type))
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format("invalid operand type '{}' for unary operator '-'", type_id_to_name(types_, op_type)),
                        "unary negation requires a signed integer type (i8, i16, i32)",
                    });
                    return INVALID_TYPE;
                }
                result = op_type;
                break;

            case TokenKind::Tilde:
                if (!types_.is_integer(op_type))
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format("invalid operand type '{}' for unary operator '~'", type_id_to_name(types_, op_type)),
                        "bitwise complement requires an integer operand",
                    });
                    return INVALID_TYPE;
                }
                result = op_type;
                break;

            default:
            {
                const Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format("invalid operand type '{}' for unary operator", type_id_to_name(types_, op_type)),
                    std::nullopt,
                });
                return INVALID_TYPE;
            }
            }

            break;
        }

        case NodeKind::PostfixUnaryExpr:
        {
            const TypeId op_type = analyze_expr(node.unary.operand);
            if (op_type == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            if (!check_lvalue(node.unary.operand))
            {
                const AstNode &operand_node = arena_.get(node.unary.operand);
                const Location location = source_file_.calculate_location(operand_node.start, operand_node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::PARSE_INVALID_ASSIGN_TARGET,
                    location,
                    "invalid increment/decrement target; expression is not assignable",
                    "target must be a mutable variable or array element",
                });
                return INVALID_TYPE;
            }

            if (arena_.get(node.unary.operand).kind == NodeKind::Identifier)
            {
                const Symbol &sym = symbols_.get_symbol(node_symbol(node.unary.operand));
                if (sym.kind == SymbolKind::Const || sym.kind == SymbolKind::Param)
                {
                    const AstNode &operand_node = arena_.get(node.unary.operand);
                    const Location location = source_file_.calculate_location(operand_node.start, operand_node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_IMMUTABLE_ASSIGNMENT,
                        location,
                        std::format("cannot mutate immutable binding '{}'", sym.name),
                        std::format("declare '{}' with 'let' instead of 'const' to allow mutation", sym.name),
                    });
                    return INVALID_TYPE;
                }
            }

            if (!types_.is_integer(op_type))
            {
                const Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format("invalid operand type '{}' for postfix operator '{}'", type_id_to_name(types_, op_type), kind_to_punc(node.unary.op)),
                    "increment and decrement require an integer operand",
                });
                return INVALID_TYPE;
            }

            result = op_type;
            break;
        }

        case NodeKind::BinaryExpr:
        {
            const TypeId lhs = analyze_expr(node.binary.lhs);

            const bool is_addr_offset =
                types_.is_address(lhs) &&
                (node.binary.op == TokenKind::Plus || node.binary.op == TokenKind::Minus);
            const TypeId rhs = analyze_expr(node.binary.rhs, is_addr_offset ? types_.u32() : lhs);

            if (lhs == INVALID_TYPE || rhs == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            if (types_.is_address(lhs) && types_.is_address(rhs) && lhs != rhs)
            {
                const Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    "cannot mix 'addr' and 'mmio' domains in binary expression",
                    "keep DMEM addresses ('addr') and peripheral registers ('mmio') strictly separate",
                });
                return INVALID_TYPE;
            }

            switch (node.binary.op)
            {
            case TokenKind::AndAnd:
            case TokenKind::OrOr:
                if (lhs != types_.bool_type() || rhs != types_.bool_type())
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format(
                            "invalid operand types '{}' and '{}' for binary operator '{}'",
                            type_id_to_name(types_, lhs),
                            type_id_to_name(types_, rhs),
                            kind_to_punc(node.binary.op)),
                        "logical operators require 'bool' operands",
                    });
                    return INVALID_TYPE;
                }
                result = types_.bool_type();
                break;

            case TokenKind::EqualEqual:
            case TokenKind::BangEqual:
                if (lhs != rhs || lhs == types_.void_type())
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format(
                            "invalid operand types '{}' and '{}' for binary operator '{}'",
                            type_id_to_name(types_, lhs),
                            type_id_to_name(types_, rhs),
                            kind_to_punc(node.binary.op)),
                        "both operands must have matching non-void types",
                    });
                    return INVALID_TYPE;
                }
                result = types_.bool_type();
                break;

            case TokenKind::Less:
            case TokenKind::LessEqual:
            case TokenKind::Greater:
            case TokenKind::GreaterEqual:
                if (lhs != rhs || (!types_.is_integer(lhs) && !types_.is_address(lhs)))
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format(
                            "invalid operand types '{}' and '{}' for binary operator '{}'",
                            type_id_to_name(types_, lhs),
                            type_id_to_name(types_, rhs),
                            kind_to_punc(node.binary.op)),
                        "relational operators require matching integer or address types",
                    });
                    return INVALID_TYPE;
                }
                result = types_.bool_type();
                break;

            case TokenKind::Plus:
            case TokenKind::Minus:
                if (types_.is_address(lhs) && rhs == types_.u32())
                {
                    result = lhs;
                    break;
                }
                if (lhs != rhs || !types_.is_integer(lhs))
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format(
                            "invalid operand types '{}' and '{}' for binary operator '{}'",
                            type_id_to_name(types_, lhs),
                            type_id_to_name(types_, rhs),
                            kind_to_punc(node.binary.op)),
                        "ensure both operands have matching types (or 'addr'/'mmio' + 'u32' for address offsets)",
                    });
                    return INVALID_TYPE;
                }
                result = lhs;
                break;

            case TokenKind::Star:
            case TokenKind::Slash:
            case TokenKind::Percent:
            case TokenKind::Ampersand:
            case TokenKind::Pipe:
            case TokenKind::Caret:
            case TokenKind::BangAmpersand:
            case TokenKind::ShiftLeft:
            case TokenKind::ShiftRight:
                if (lhs != rhs || !types_.is_integer(lhs))
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format(
                            "invalid operand types '{}' and '{}' for binary operator '{}'",
                            type_id_to_name(types_, lhs),
                            type_id_to_name(types_, rhs),
                            kind_to_punc(node.binary.op)),
                        "arithmetic and bitwise operators require matching integer operands",
                    });
                    return INVALID_TYPE;
                }
                result = lhs;
                break;

            default:
            {
                const Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format(
                        "invalid operand types '{}' and '{}' for binary operator",
                        type_id_to_name(types_, lhs),
                        type_id_to_name(types_, rhs)),
                    std::nullopt,
                });
                return INVALID_TYPE;
            }
            }

            break;
        }

        case NodeKind::AssignExpr:
        {
            const AstNode &lhs_node = arena_.get(node.binary.lhs);
            const TypeId lhs_type = analyze_expr(node.binary.lhs);
            if (lhs_type == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            if (!check_lvalue(node.binary.lhs))
            {
                const Location location = source_file_.calculate_location(lhs_node.start, lhs_node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::PARSE_INVALID_ASSIGN_TARGET,
                    location,
                    "invalid assignment target; expression is not assignable",
                    "left-hand side must be a mutable variable, array element, or field",
                });
                return INVALID_TYPE;
            }

            if (lhs_node.kind == NodeKind::Identifier)
            {
                const Symbol &sym = symbols_.get_symbol(node_symbol(node.binary.lhs));
                if (sym.kind == SymbolKind::Const || sym.kind == SymbolKind::Param)
                {
                    const Location location = source_file_.calculate_location(lhs_node.start, lhs_node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_IMMUTABLE_ASSIGNMENT,
                        location,
                        std::format("cannot assign to immutable binding '{}'", sym.name),
                        std::format("declare '{}' with 'let' instead of 'const' to allow mutation", sym.name),
                    });
                    return INVALID_TYPE;
                }
            }

            const TypeId rhs_type = analyze_expr(node.binary.rhs, lhs_type);
            if (rhs_type == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            if (node.binary.op == TokenKind::Assign)
            {
                if (lhs_type != rhs_type)
                {
                    const AstNode &rhs_node = arena_.get(node.binary.rhs);
                    const Location location = source_file_.calculate_location(rhs_node.start, rhs_node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format(
                            "type mismatch: expected '{}', found '{}'",
                            type_id_to_name(types_, lhs_type),
                            type_id_to_name(types_, rhs_type)),
                        "use an explicit 'as' cast if a type conversion is intended",
                    });
                    return INVALID_TYPE;
                }
            }
            else if (node.binary.op == TokenKind::PlusEqual || node.binary.op == TokenKind::MinusEqual)
            {
                const bool valid_addr_offset = types_.is_address(lhs_type) && rhs_type == types_.u32();
                const bool valid_int_op = types_.is_integer(lhs_type) && lhs_type == rhs_type;
                if (!valid_addr_offset && !valid_int_op)
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format(
                            "invalid operand types '{}' and '{}' for compound assignment '{}'",
                            type_id_to_name(types_, lhs_type),
                            type_id_to_name(types_, rhs_type),
                            kind_to_punc(node.binary.op)),
                        "operands must be matching integers or an address with a 'u32' offset",
                    });
                    return INVALID_TYPE;
                }
            }
            else
            {
                if (!types_.is_integer(lhs_type) || lhs_type != rhs_type)
                {
                    const Location location = source_file_.calculate_location(node.start, node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format(
                            "invalid operand types '{}' and '{}' for compound assignment '{}'",
                            type_id_to_name(types_, lhs_type),
                            type_id_to_name(types_, rhs_type),
                            kind_to_punc(node.binary.op)),
                        "compound assignment requires matching integer operands",
                    });
                    return INVALID_TYPE;
                }
            }

            result = lhs_type;
            break;
        }

        case NodeKind::CallExpr:
        {
            const AstNode &callee_node = arena_.get(node.list.extra_node);
            if (callee_node.kind == NodeKind::FieldAccessExpr)
            {
                const TypeId target_type = analyze_expr(callee_node.member.target);
                if (target_type == INVALID_TYPE)
                {
                    return INVALID_TYPE;
                }

                const std::string_view method = source_file_.extract_source(callee_node.member.member_name.start, callee_node.member.member_name.end);
                if (!types_.is_address(target_type))
                {
                    const Location location = source_file_.calculate_location(callee_node.start, callee_node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_INVALID_FIELD_ACCESS,
                        location,
                        std::format("no method '{}' found on type '{}'", method, type_id_to_name(types_, target_type)),
                        "built-in '.read()' and '.write()' methods are available on 'addr' and 'mmio'",
                    });
                    return INVALID_TYPE;
                }

                const std::span<const NodeIndex> args = arena_.get_list(node.list.list_start, node.list.list_count);
                if (method == "read")
                {
                    if (!args.empty())
                    {
                        const Location location = source_file_.calculate_location(node.start, node.end);
                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_INVALID_ARG_COUNT,
                            location,
                            std::format("method 'read' expects 0 argument(s), but {} were provided", args.size()),
                            std::nullopt,
                        });
                        return INVALID_TYPE;
                    }

                    result = types_.u32();

                    break;
                }
                if (method == "write")
                {
                    if (args.size() != 1)
                    {
                        const Location location = source_file_.calculate_location(node.start, node.end);
                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_INVALID_ARG_COUNT,
                            location,
                            std::format("method 'write' expects 1 argument(s), but {} were provided", args.size()),
                            std::nullopt,
                        });
                        return INVALID_TYPE;
                    }

                    const TypeId val_type = analyze_expr(args[0], types_.u32());
                    if (val_type == INVALID_TYPE)
                    {
                        return INVALID_TYPE;
                    }
                    if (val_type != types_.u32())
                    {
                        const AstNode &arg_node = arena_.get(args[0]);
                        const Location location = source_file_.calculate_location(arg_node.start, arg_node.end);

                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_TYPE_MISMATCH,
                            location,
                            std::format("type mismatch: expected 'u32', found '{}'", type_id_to_name(types_, val_type)),
                            "use an explicit 'as u32' cast",
                        });
                        return INVALID_TYPE;
                    }

                    result = types_.void_type();

                    break;
                }
                if (method == "read_u8")
                {
                    if (!args.empty())
                    {
                        const Location location = source_file_.calculate_location(node.start, node.end);
                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_INVALID_ARG_COUNT,
                            location,
                            std::format("method 'read_u8' expects 0 argument(s), but {} were provided", args.size()),
                            std::nullopt,
                        });
                        return INVALID_TYPE;
                    }

                    result = types_.u8();
                    break;
                }
                if (method == "write_u8")
                {
                    if (args.size() != 1)
                    {
                        const Location location = source_file_.calculate_location(node.start, node.end);
                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_INVALID_ARG_COUNT,
                            location,
                            std::format("method 'write_u8' expects 1 argument(s), but {} were provided", args.size()),
                            std::nullopt,
                        });
                        return INVALID_TYPE;
                    }

                    const TypeId val_type = analyze_expr(args[0], types_.u8());
                    if (val_type == INVALID_TYPE)
                    {
                        return INVALID_TYPE;
                    }
                    if (val_type != types_.u8())
                    {
                        const AstNode &arg_node = arena_.get(args[0]);
                        const Location location = source_file_.calculate_location(arg_node.start, arg_node.end);
                        diagnostics_.report({
                            ErrorSeverity::ERROR,
                            ErrorCode::SEMA_TYPE_MISMATCH,
                            location,
                            std::format("type mismatch: expected 'u8', found '{}'", type_id_to_name(types_, val_type)),
                            "use an explicit 'as u8' cast",
                        });
                        return INVALID_TYPE;
                    }

                    result = types_.void_type();
                    break;
                }

                const Location location = source_file_.calculate_location(
                    callee_node.member.member_name.start,
                    callee_node.member.member_name.end);

                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_INVALID_FIELD_ACCESS,
                    location,
                    std::format("unknown method '{}' on type '{}'", method, type_id_to_name(types_, target_type)),
                    "valid methods on 'addr' and 'mmio' are 'read', 'write', 'read_u8', and 'write_u8'",
                });
                return INVALID_TYPE;
            }

            if (callee_node.kind != NodeKind::Identifier)
            {
                const Location location = source_file_.calculate_location(callee_node.start, callee_node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    "expression is not callable",
                    "only named functions declared with 'func' can be invoked",
                });
                return INVALID_TYPE;
            }

            const std::string_view func_name = source_file_.extract_source(callee_node.start, callee_node.end);
            const SymbolId func_id = symbols_.lookup(func_name);
            if (func_id == INVALID_SYMBOL)
            {
                const Location location = source_file_.calculate_location(callee_node.start, callee_node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_UNDEFINED_SYMBOL,
                    location,
                    std::format("use of undeclared function '{}'", func_name),
                    std::format("declare '{}' with 'func' before calling it", func_name),
                });
                return INVALID_TYPE;
            }

            const Symbol &func_sym = symbols_.get_symbol(func_id);
            if (func_sym.kind != SymbolKind::Func)
            {
                const Location location = source_file_.calculate_location(callee_node.start, callee_node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format("expression of type '{}' is not callable", type_id_to_name(types_, func_sym.type)),
                    "only functions declared with 'func' can be invoked",
                });
                return INVALID_TYPE;
            }

            node_symbols_[node.list.extra_node] = func_id;
            node_symbols_[expr_node] = func_id;

            const std::span<const TypeId> expected_params = symbols_.get_param_types(func_id);
            const std::span<const NodeIndex> args = arena_.get_list(node.list.list_start, node.list.list_count);
            if (args.size() != expected_params.size())
            {
                const Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_INVALID_ARG_COUNT,
                    location,
                    std::format(
                        "function '{}' expects {} argument(s), but {} were provided",
                        func_name,
                        expected_params.size(),
                        args.size()),
                    std::nullopt,
                });
                return INVALID_TYPE;
            }

            bool arg_error = false;
            for (std::size_t i = 0; i < args.size(); ++i)
            {
                const TypeId arg_type = analyze_expr(args[i], expected_params[i]);
                if (arg_type == INVALID_TYPE)
                {
                    arg_error = true;
                    continue;
                }

                if (arg_type != expected_params[i])
                {
                    const AstNode &arg_node = arena_.get(args[i]);
                    const Location location = source_file_.calculate_location(arg_node.start, arg_node.end);
                    diagnostics_.report({
                        ErrorSeverity::ERROR,
                        ErrorCode::SEMA_TYPE_MISMATCH,
                        location,
                        std::format(
                            "type mismatch: expected '{}', found '{}'",
                            type_id_to_name(types_, expected_params[i]),
                            type_id_to_name(types_, arg_type)),
                        "use an explicit 'as' cast if a type conversion is intended",
                    });
                    arg_error = true;
                }
            }

            if (arg_error)
            {
                return INVALID_TYPE;
            }

            result = func_sym.type;
            break;
        }

        case NodeKind::IndexExpr:
        {
            const TypeId base_type = analyze_expr(node.binary.lhs);
            const TypeId index_type = analyze_expr(node.binary.rhs, types_.u32());
            if (base_type == INVALID_TYPE || index_type == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            const Type &base_desc = types_.get(base_type);
            if (base_desc.kind != TypeKind::Array)
            {
                const AstNode &lhs_node = arena_.get(node.binary.lhs);
                const Location location = source_file_.calculate_location(lhs_node.start, lhs_node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_INVALID_INDEX_ACCESS,
                    location,
                    std::format("cannot index into expression of type '{}'", type_id_to_name(types_, base_type)),
                    "only 'array[T]' or 'array[T, N]' values can be indexed",
                });
                return INVALID_TYPE;
            }

            if (!types_.is_integer(index_type))
            {
                const AstNode &rhs_node = arena_.get(node.binary.rhs);
                const Location location = source_file_.calculate_location(rhs_node.start, rhs_node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_INVALID_INDEX_ACCESS,
                    location,
                    std::format("array index must be an integer type, found '{}'", type_id_to_name(types_, index_type)),
                    "use an integer index such as 'u32' or 'i32'",
                });
                return INVALID_TYPE;
            }

            result = base_desc.elem_type;
            break;
        }

        case NodeKind::CastExpr:
        {
            const TypeId src_type = analyze_expr(node.binary.lhs);
            const TypeId dst_type = resolve_type_node(node.binary.rhs);
            if (src_type == INVALID_TYPE || dst_type == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            const bool valid_cast =
                (src_type == dst_type) ||
                (types_.is_integer(src_type) && types_.is_integer(dst_type)) ||
                (types_.is_integer(src_type) && types_.is_address(dst_type)) ||
                (types_.is_address(src_type) && types_.is_integer(dst_type)) ||
                (types_.is_address(src_type) && types_.is_address(dst_type)) ||
                (src_type == types_.bool_type() && types_.is_integer(dst_type)) ||
                (src_type == types_.char_type() && types_.is_integer(dst_type)) ||
                (types_.is_integer(src_type) && dst_type == types_.char_type());

            if (!valid_cast)
            {
                const Location location = source_file_.calculate_location(node.start, node.end);
                diagnostics_.report({
                    ErrorSeverity::ERROR,
                    ErrorCode::SEMA_TYPE_MISMATCH,
                    location,
                    std::format(
                        "cannot cast expression of type '{}' to '{}'",
                        type_id_to_name(types_, src_type),
                        type_id_to_name(types_, dst_type)),
                    std::nullopt,
                });
                return INVALID_TYPE;
            }

            result = dst_type;
            break;
        }

        case NodeKind::SizeofExpr:
        {
            const TypeId target_type = resolve_type_node(node.unary.operand);
            if (target_type == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            result = types_.u32();
            break;
        }

        case NodeKind::FieldAccessExpr:
        {
            const TypeId target_type = analyze_expr(node.member.target);
            if (target_type == INVALID_TYPE)
            {
                return INVALID_TYPE;
            }

            const std::string_view member = source_file_.extract_source(
                node.member.member_name.start,
                node.member.member_name.end);
            const Location location = source_file_.calculate_location(
                node.member.member_name.start,
                node.member.member_name.end);
            diagnostics_.report({
                ErrorSeverity::ERROR,
                ErrorCode::SEMA_INVALID_FIELD_ACCESS,
                location,
                std::format("cannot access field '{}' on type '{}'", member, type_id_to_name(types_, target_type)),
                std::nullopt,
            });
            return INVALID_TYPE;
        }

        default:
            return INVALID_TYPE;
        }

        node_types_[expr_node] = result;
        return result;
    }

} // namespace noralite::compiler