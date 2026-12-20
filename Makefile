IVERILOG := iverilog
VVP := vvp
FLAGS := -g2012 -Wall

RTL_DIR := rtl
TB_DIR := tb
BUILD_DIR := build
RTL_BUILD_DIR := $(BUILD_DIR)/rtl

RTL_FILES := $(wildcard $(RTL_DIR)/*/*.v)
TB_FILES := $(wildcard $(TB_DIR)/*/tb_*.v)
VVP_FILES := $(patsubst %.v, $(RTL_BUILD_DIR)/%.vvp, $(notdir $(TB_FILES)))

vpath %.v $(sort $(dir $(TB_FILES)))

all: $(VVP_FILES)

$(RTL_BUILD_DIR)/%.vvp: %.v $(RTL_FILES)
	@mkdir -p $(RTL_BUILD_DIR)
	$(IVERILOG) $(FLAGS) -o $@ $< $(RTL_FILES)

.PHONY: all soc test clean asm test-asm test-riscv

soc: $(RTL_BUILD_DIR)/tb_noralite_soc.vvp

test: $(VVP_FILES)
	@set -e; for sim in $(VVP_FILES); do echo "Running $$sim..."; $(VVP) $$sim; done

clean:
	rm -rf $(BUILD_DIR)

asm:
	cmake -B build/asm -S .
	cmake --build build/asm

test-asm: asm
	ctest --test-dir build/asm --output-on-failure

test-riscv: all asm
	python3 scripts/run_riscv_tests.py


run-%: programs/asm/%.s soc asm
	@mkdir -p $(BUILD_DIR)/programs
	./build/asm/nora-asm $< -o $(BUILD_DIR)/programs/$*.hex
	$(VVP) $(RTL_BUILD_DIR)/tb_noralite_soc.vvp +HEX=$(BUILD_DIR)/programs/$*.hex