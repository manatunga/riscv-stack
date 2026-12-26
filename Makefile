IVERILOG := iverilog
VVP := vvp
FLAGS := -g2012 -Wall

RTL_DIR := rtl
TB_DIR := tb
BUILD_DIR := build
RTL_BUILD_DIR := $(BUILD_DIR)/rtl
ASM_BUILD_DIR := $(BUILD_DIR)/asm
COMPILER_BUILD_DIR := $(BUILD_DIR)/compiler
PROG_BUILD_DIR := $(BUILD_DIR)/programs
SOC_SMOKE_ASM := programs/asm/00_soc_smoke_test.s
SOC_SMOKE_HEX := $(BUILD_DIR)/soc_smoke_test.hex
THIRD_PARTY_DIR := third_party
RISCV_TESTS_DIR := $(THIRD_PARTY_DIR)/riscv-tests

RTL_FILES := $(wildcard $(RTL_DIR)/*/*.v)
TB_FILES := $(wildcard $(TB_DIR)/*/tb_*.v)
VVP_FILES := $(patsubst %.v, $(RTL_BUILD_DIR)/%.vvp, $(notdir $(TB_FILES)))

vpath %.v $(sort $(dir $(TB_FILES)))

.PHONY: all soc test clean asm test-asm compiler test-compiler test-riscv test-all

# Default: compile all RTL modules and testbenches
all: $(VVP_FILES)

$(RTL_BUILD_DIR)/%.vvp: %.v $(RTL_FILES)
	@mkdir -p $(RTL_BUILD_DIR)
	$(IVERILOG) $(FLAGS) -o $@ $< $(RTL_FILES)

soc: $(RTL_BUILD_DIR)/tb_noralite_soc.vvp

$(SOC_SMOKE_HEX): $(SOC_SMOKE_ASM) asm
	@mkdir -p $(BUILD_DIR)
	./$(ASM_BUILD_DIR)/nora-asm $< -o $@

test: $(VVP_FILES) $(SOC_SMOKE_HEX)
	@set -e; for sim in $(VVP_FILES); do echo "Running $$sim..."; $(VVP) $$sim; done

clean:
	rm -rf $(BUILD_DIR)

# Build and test the C++20 assembler (nora-asm)
asm:
	cmake -S . -B $(ASM_BUILD_DIR)
	cmake --build $(ASM_BUILD_DIR) --target nora-asm

test-asm: $(SOC_SMOKE_HEX)
	cmake -S . -B $(ASM_BUILD_DIR)
	cmake --build $(ASM_BUILD_DIR)
	ctest --test-dir $(ASM_BUILD_DIR) -R "^test_" --output-on-failure

# Build and test the C++20 compiler (nora-cc)
cc:
	cmake -S . -B $(COMPILER_BUILD_DIR)
	cmake --build $(COMPILER_BUILD_DIR) --target nora-cc

test-cc:
	cmake -S . -B $(COMPILER_BUILD_DIR)
	cmake --build $(COMPILER_BUILD_DIR)
	ctest --test-dir $(COMPILER_BUILD_DIR) -R "^compiler\." --output-on-failure

# Run official RISC-V RV32I compliance suite
$(RISCV_TESTS_DIR):
	@mkdir -p $(THIRD_PARTY_DIR)
	git clone --depth 1 https://github.com/riscv-software-src/riscv-tests.git $(RISCV_TESTS_DIR)

setup-riscv-tests: $(RISCV_TESTS_DIR)

test-riscv: all asm $(RISCV_TESTS_DIR)
	python3 scripts/run_riscv_tests.py

# Run every RTL, assembler, and compiler test suite
test-all: test test-asm test-compiler test-riscv

# Assemble and run an assembly program (programs/asm/<sample>.s)
run-asm-%: programs/asm/%.s soc asm
	@mkdir -p $(PROG_BUILD_DIR)
	./$(ASM_BUILD_DIR)/nora-asm $< -o $(PROG_BUILD_DIR)/$*.hex
	$(VVP) $(RTL_BUILD_DIR)/tb_noralite_soc.vvp +HEX=$(PROG_BUILD_DIR)/$*.hex

# Compile, assemble, and run a NORAlang program (programs/nora/<sample>.nora)
run-nora-%: programs/nora/%.nora soc asm compiler
	@mkdir -p $(PROG_BUILD_DIR)
	./$(COMPILER_BUILD_DIR)/nora-cc $< -o $(PROG_BUILD_DIR)/$*.s
	./$(ASM_BUILD_DIR)/nora-asm $(PROG_BUILD_DIR)/$*.s -o $(PROG_BUILD_DIR)/$*.hex
	$(VVP) $(RTL_BUILD_DIR)/tb_noralite_soc.vvp +HEX=$(PROG_BUILD_DIR)/$*.hex
