cmake_minimum_required(VERSION 3.20)
project(noralite_asm LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

# Core assembler library (shared by CLI executable and test suite)
add_library(noralite_asm_lib STATIC
    src/assembler/diagnostics/diagnostics.cpp
    src/assembler/isa/registers.cpp
    src/assembler/isa/instructions.cpp
    src/assembler/frontend/lexer.cpp
    src/assembler/frontend/parser.cpp
    src/assembler/backend/symbol_table.cpp
    src/assembler/backend/codegen.cpp
    src/assembler/io/file_io.cpp
)

target_include_directories(noralite_asm_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/assembler
)

# CLI executable
add_executable(nora-asm
    src/assembler/main.cpp
)
target_link_libraries(nora-asm PRIVATE noralite_asm_lib)

# CTest unit & golden test targets
enable_testing()

foreach(test_name IN ITEMS test_isa test_frontend test_end_to_end)
    add_executable(${test_name} tests/assembler/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE noralite_asm_lib)
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
