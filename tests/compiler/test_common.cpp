#include <sstream>

#include "../../src/compiler/common/diagnostics.hpp"
#include "../../src/compiler/common/source_file.hpp"
#include "test_helpers.hpp"

using namespace noralite::compiler;

void test_source_file_slicing_and_locations()
{
    SourceFile file("test.nora", "let x: u32 = 10;\nlet y: u8 = 20;");

    CHECK(file.filename() == "test.nora");
    CHECK(file.extract_source(0, 3) == "let");

    const Location loc1 = file.calculate_location(0, 3);
    CHECK(loc1.row == 1);
    CHECK(loc1.col == 1);
    CHECK(loc1.length == 3);

    const Location loc2 = file.calculate_location(21, 22);
    CHECK(loc2.row == 2);
    CHECK(loc2.col == 5);
    CHECK(loc2.length == 1);
}

void test_source_file_get_line_edge_cases()
{
    SourceFile file("lines.nora", "first\nsecond\r\nthird");

    CHECK(file.get_line(1) == "first");
    CHECK(file.get_line(2) == "second");
    CHECK(file.get_line(3) == "third");
    CHECK(file.get_line(0).empty());
    CHECK(file.get_line(99).empty());
}

void test_diagnostics_severity_and_error_state()
{
    Diagnostics diag{};

    CHECK(!diag.has_errors());

    diag.report({ErrorSeverity::WARNING});
    CHECK(!diag.has_errors());
    CHECK(diag.entries().size() == 1);

    diag.report({ErrorSeverity::ERROR});
    CHECK(diag.has_errors());
    CHECK(diag.entries().size() == 2);
}

void test_diagnostics_render_output()
{
    SourceFile file("uart.nora", "let x = @;");
    Diagnostics diag;

    diag.report({
        ErrorSeverity::ERROR,
        ErrorCode::LEX_INVALID_CHAR,
        file.calculate_location(8, 9),
        "unexpected character '@'",
        "remove this character or check for a typo",
    });

    std::ostringstream oss;
    diag.render(file, oss);

    const std::string output = oss.str();
    CHECK(output.find("uart.nora:1:9") != std::string::npos);
    CHECK(output.find("let x = @;") != std::string::npos);
    CHECK(output.find("^") != std::string::npos);
    CHECK(output.find("= help: remove this character or check for a typo") != std::string::npos);
}

int main()
{
    test_source_file_slicing_and_locations();
    test_source_file_get_line_edge_cases();
    test_diagnostics_severity_and_error_state();
    test_diagnostics_render_output();

    return 0;
}