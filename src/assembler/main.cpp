/// @file main.cpp
/// @brief CLI entry point and pipeline orchestrator for the NORAlite RV32I assembler.

#include <filesystem>
#include <format>
#include <iostream>
#include <string_view>

#include "backend/codegen.hpp"
#include "backend/symbol_table.hpp"
#include "diagnostics/diagnostics.hpp"
#include "frontend/lexer.hpp"
#include "frontend/parser.hpp"
#include "io/file_io.hpp"

/// @brief Parses CLI arguments and executes the 6-stage RV32I assembly pipeline.
/// @param argc Argument count passed from the OS.
/// @param argv Argument vector containing input/output file paths and flags.
/// @return 0 on successful assembly, 1 on CLI, I/O, or assembly errors.
int main(int argc, char *argv[])
{
    using namespace noralite::assembler;

    std::filesystem::path input_path;
    std::filesystem::path output_path;

    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg = argv[i];
        if (arg == "-o")
        {
            if (i + 1 >= argc)
            {
                std::cerr << "error: missing output path after '-o'\n";
                return 1;
            }

            output_path = argv[++i];
        }
        else if (arg.starts_with('-'))
        {
            std::cerr << std::format("error: unknown option '{}'\n", arg);
            return 1;
        }
        else if (input_path.empty())
        {
            input_path = arg;
        }
        else
        {
            std::cerr << std::format("error: unexpected argument '{}'\n", arg);
            return 1;
        }
    }

    if (input_path.empty())
    {
        std::cerr << "usage: nora-asm <input.s> [-o <output.hex>]\n";
        return 1;
    }

    if (output_path.empty())
    {
        output_path = input_path;
        output_path.replace_extension(".hex");
    }

    const auto source = read_source_file(input_path);
    if (!source)
    {
        std::cerr << std::format("error: could not read input file '{}'\n", input_path.string());
        return 1;
    }

    Diagnostics diagnostics;

    const TokenList tokens = Lexer::tokenize(*source, diagnostics);
    const ProgramIR program = Parser::parse(tokens, diagnostics);

    if (diagnostics.has_error())
    {
        diagnostics.render(input_path.string(), *source);
        return 1;
    }

    const SymbolMap symbols = resolve(program, diagnostics);
    const MachineCode code = CodeGen::generate(program, symbols, diagnostics);

    if (diagnostics.has_error())
    {
        diagnostics.render(input_path.string(), *source);
        return 1;
    }

    if (!write_hex_file(output_path, code))
    {
        std::cerr << std::format("error: could not write output file '{}'\n", output_path.string());
        return 1;
    }

    std::cout << std::format("assembled {} instructions -> {}\n", code.size(), output_path.string());
    return 0;
}
