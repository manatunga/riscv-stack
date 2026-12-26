# NORAlite

> Current Status: Phase 7 — Custom NoraLang and `nora-cc` Compiler. Custom RV32I Assembler Built & Verified (38/38 Official `riscv-tests` Passing)

<img src="https://img.shields.io/badge/language-Verilog%20%7C%20C++20%20%7C%20RISC--V%20Assembly-blue?style=for-the-badge">&nbsp;&nbsp; <img src="https://img.shields.io/badge/License-MIT-green.svg?style=for-the-badge">

**NORAlite\*** is a 32-bit (RV32I) computer system based on the RISC-V architecture, engineered from scratch in synthesizable Verilog — spanning primitive logic gates up to a custom assembler and compiler.

Built with a strict bottom-up philosophy, the project eliminates high-level black-box abstractions to reconstruct every layer of a general-purpose computing stack:

- Hardware RTL: Primitive logic gates, 32-bit ALU, sequential registers, RAM, ROM, and a full 32-bit CPU.
- Software Toolchain: A custom assembler (`nora-asm`) and a compiler (`nora-cc`) targeting a custom language (`noralang`).
  - `.nora` file program ——(compiled with `nora-cc`)——> `.s` RISC-V assembly program ——(assembled with `nora-asm`)——> `.hex` machine code executable ——> fed into NORAlite SoC to execute.

_\*Fun fact: NORA stands for "No One Reads Assembly"._

## Architecture

NORAlite implements a minimalistic, general-purpose full-stack computer system based on the 32-bit RISC-V integer base set (RV32I).

Below is the architecture at a glance as a stack:

```
+--------------------------------------------------------+
|                   SOFTWARE TOOLCHAIN                   |
|                                                        |
|   [ Custom Language / C ]  --->  [ Custom Assembler ]  |
|                                          |             |
|                                  (RV32I Machine Code)  |
+------------------------------------------|-------------+
                                           v
+--------------------------------------------------------+
|                   HARDWARE SOC LAYER                   |
|                                                        |
|   [ Instruction ROM ] ---> instr[31:0]                 |
|           ^                     |                      |
|     imem_addr[31:0]             v                      |
|           |           +-------------------+            |
|           +-----------|     RV32I CPU     |            |
|                       |      (cpu32)      |            |
|           +---------->|                   |---+        |
|           |           +-------------------+   |        |
|   dmem_rdata[31:0]                      dmem_addr/     |
|           |                             wdata/wstrb    |
|   [ Address Decoder ] <-----------------------+        |
|      |           |                                     |
|      v           v                                     |
| [ Data RAM ]  [ MMIO ]                                 |
+--------------------------------------------------------+

```

### NORAlite Hardware SoC

At the core of its hardware, NORAlite houses a Harvard-style single-cycle processor integrating core components (ALU, program counter, 32 general-purpose registers, branch unit, control unit, and LSU). Strip away all abstraction, and the hardware of NORAlite is an amalgamation of self-created primitive logic gates (`AND`, `OR`, `NOT`, and `NAND`).

Alongside the RISC-V CPU, NORAlite also contains dedicated external RAM and ROM modules wired into the CPU at a top-level SoC module. This paves the way for much more convenient testing and allows for modular peripheral upgrades in the future.


#### Elaborated Hardware SoC & CPU Schematic

_Generated directly from NORAlite's structural Verilog RTL via AMD Vivado RTL Elaboration:_

**SoC:**

<p align="center">
  <img src="assets/soc_schematic.svg" alt="NORAlite SoC RTL Schematic" width="100%">
</p>

**CPU:**

<p align="center">
  <img src="assets/cpu_schematic.svg" alt="NORAlite SoC RTL Schematic" width="100%">
</p>

### nora-asm and nora-cc

Towards the software stack built on NORAlite, this computer system features a fully handcrafted two-pass RV32I Assembler, comprised of a batch (eager), zero-copy lexer, a line-oriented LL(2) recusive descent parser, and a two-pass encoder that is able to compile any RISC-V Assembly written for the RV32I integer-set down to a machine-code hex file, that can be directly consumed and executed by the NORAlite SoC.

Alongside the assembler is the fully handcrafted compiler built for translating custom `.nora` NoraLang programs directly to valid RISC-V assembly tailored to NORAlite's architecture. Features a pull-based (streaming), zero-copy lexer, a hybrid recursive-descent + pratt LL(2) parser that constructs a data-oriented flat arena AST, and a two-pass, data-oriented and strictly-typed semantic analyzer that verifies the AST.

One of the main focal points of this custom language is to tackle a major issue in Developer Experience when it comes to handling diagnostics and errors, as most developer tools (minus a few exceptions) are often unorganised and verbose due to boilerplate. Hence, both `nora-asm` and `nora-cc` have built-in ergonomic diagnostics that are readable, concise yet communicates the exact error or problem occured during compiling or assembling. Inspired from `rustc`'s diagnostical outputs.

An example of Nora Compiler's error output (Nora Assembler also contains the exact diagnostic output layout):

```
error: expected '(', found '{'
  --> test.nora:43:13
   |
43 |         asm { "nop" };
   |             ^
   = help: add asm instructions within '()' after 'asm'
```

## Hardware Specifications

| Subsystem                    | Specification                                                                                                                                              |
| :--------------------------- | :--------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **ISA**                      | RISC-V RV32I (32-bit Base Integer Set — R, I, S, B, U, and J formats)                                                                                      |
| **Microarchitecture**        | Single-cycle Harvard-style core (`CPI = 1.0`)                                                                                                              |
| **Word & Address Width**     | 32-bit datapath, 32-bit byte-addressed memory space                                                                                                        |
| **Register File**            | 32 × 32-bit registers (`x0`–`x31`, `x0` hardwired to `0`), 2 async read / 1 sync write                                                                     |
| **ALU (`alu32`)**            | Gate-level ripple-carry adder/subtractor, 5-stage barrel shifter, `SLT`/`SLTU`, bitwise logic                                                              |
| **Execution Units**          | Dedicated `branch_unit`, 5-format `imm_gen`, and byte-aligning `lsu` (`wstrb[3:0]`)                                                                        |
| **Instruction ROM (`imem`)** | 16 KB (`4,096` × 32-bit words) at `0x0000_0000`–`0x0000_3FFF` (`$readmemh` initialized)                                                                    |
| **Data RAM (`dmem`)**        | 16 KB (`4,096` × 32-bit words) at `0x0000_0000`–`0x0000_3FFF`, byte-masked writes (`SB`/`SH`/`SW`)                                                         |
| **MMIO Peripherals**         | `0x1000_0000` UART TX Console · `0x1000_0004` Integer Debug · `0x1000_0008` System Halt                                                                    |
| **Design Methodology**       | Structural gate-level datapath (`and_gate`, `or_gate`, `xor_gate`, `not_gate`, `nand_gate`, `nor_gate` & `dff` primitives) + combinational control decoder |
| **Compliance**               | Verified against official [`riscv-tests`](https://github.com/riscv-software-src/riscv-tests) (`38/38` `rv32ui` base integer tests passing end-to-end)      |

## Quick Start

### Prerequisites

- **Icarus Verilog** (`iverilog` and `vvp`)
- **GNU Make** (`make`)
- **CMake `3.20+`** (`cmake`)
- A **C++20** compiler (`g++` or `clang++`)
- **Python 3** & **Git** (required only for `make test-riscv` compliance suite)

### Build & Run Simulations

```bash
# Clone the repository
git clone https://github.com/manatunga/riscv-stack
cd riscv-stack

# Compile all RTL modules and testbenches
make

# Run the full RV32I CPU integration testbench
vvp build/rtl/tb_cpu32.vvp

# Or run every RTL unit and SoC integration testbench in build/rtl/
make test

# Build and test the C++20 assembler (nora-asm)
make asm
make test-asm

# Build and test the C++20 compiler (nora-cc)
make cc
make test-cc

# Run official RISC-V RV32I compliance suite (auto-clones riscv-tests on first run)
make test-riscv

# Run every RTL, assembler, compiler, and compliance test suite
make test-all

# Assemble a program into Verilog hex
./build/asm/nora-asm programs/asm/00_soc_smoke_test.s -o build/sample.hex

# Assemble and run an assembly sample (programs/asm/<sample>.s) on the SoC in one go
make run-asm-<sample> # filename without the '.s' extension

# Compile, assemble, and run a NORAlang program (programs/nora/<sample>.nora) on the SoC
make run-nora-<sample> # filename without the '.nora' extension
```

## Current Status

### Section I: The Hardware

#### Phase 1 - Logic Gates Foundation

<details>
<summary> Click to expand checklist </summary>

- [x] Create Verilog modules for primitive logic gates (And, Or, Not, Nand, Nor, Xor, Mux, and DMux)
- [x] Construct Verilog modules for 32-bit buses (And32, Or32, Not32, Xor32, and Mux32)
- [x] Build Verilog modules for multi-way variants (Or32Way, Nor32Way, Mux4Way, Mux8Way, Mux4Way32, Mux8Way32, DMux4Way, and DMux8Way)

</details>

#### Phase 2 - Arithmetic Logic Unit

<details>
<summary> Click to expand checklist </summary>

- [x] Build 32-bit arithmetic circuits for ALU32 (HalfAdder, FullAdder, Add32, Inc32, BarrelShift32)
- [x] Construct the 32-bit Arithmetic Logic Unit (ALU32)

</details>

#### Phase 3 - Sequential Logic, Registers and Counter

<details>
<summary> Click to expand checklist </summary>

- [x] Create the Data Flip-Flop, 1-bit, and 32-bit loadable registers
- [x] Build the 32 general-purpose 32-bit registers (Register File)
- [x] Construct the Program Counter (PC)

</details>

#### Phase 4 - Central Processing Unit

<details>
<summary> Click to expand checklist </summary>

- [x] Build the Immediate Generator module (Sign Extension Unit)
- [x] Construct the Branch Comparator Unit module
- [x] Create the Load-Store Unit (LSU)
- [x] Implement the Instruction Decoder and Control Unit
- [x] Assemble NORAlite's RV32I Central Processing Unit (CPU)

</details>

#### Phase 5 - Hardware SoC Layer

<details>
<summary> Click to expand checklist </summary>

- [x] Construct the instruction Read-Only Memory (ROM)
- [x] Build the data Random Access Memory (RAM)
- [x] Create the memory address decoder
- [x] Add memory-mapped I/O (MMIO)
- [x] Assemble the complete RV32I NORAlite computer system (SoC)

</details>

### Section II: The Software

#### Phase 6 - RV32I Assembler

<details>
<summary> Click to expand checklist </summary>

- [x] Set diagnostic classifications and data structures for stored diagnostics (`diagnostics/`: `diagnostics.hpp` & `diagnostics.cpp`).
- [x] Separate source location tracking into its own header for cross-module reuse (`diagnostics/source_location.hpp`).
- [x] Add register lookup table (hardware names and ABI aliases) with parsing helpers (`isa/`: `registers.hpp` & `registers.cpp`).
- [x] Add static ISA specification table for all 40 core RV32I instructions and lookup function (`isa/`: `instructions.hpp` & `instructions.cpp`).
- [x] Define lexical token types, zero-copy token metadata structures, and formatting helpers (`frontend/token.hpp`).
- [x] Construct a batch (eager), zero-copy lexer with radix literal scanning and error reporting (`frontend/`: `lexer.hpp` & `lexer.cpp`).
- [x] Implement a line-oriented LL(2) recursive-descent parser with panic-mode error recovery (`frontend/`: `parser.hpp` & `parser.cpp`).
- [x] Build Pass 1 symbol table resolver to map label definitions to byte addresses (`backend/`: `symbol_table.hpp` & `symbol_table.cpp`).
- [x] Implement Pass 2 RV32I instruction encoder and bit-packer (`backend/`: `codegen.hpp` & `codegen.cpp`).
- [x] Add file reader, Verilog $readmemh hex emitter, and CLI pipeline driver (`io/file_io.hpp`, `io/file_io.cpp` & `main.cpp`).
- [x] Add unit and golden end-to-end tests verifying all 40 RV32I encodings and error diagnostics (`tests/assembler/`).
- [x] Verify end-to-end SoC + assembler integration against the official RISC-V `rv32ui` compliance suite (`38/38` passing via `scripts/run_riscv_tests.py`).
- [x] Add sample RV32I assembly programs executable to test SoC and Assembler toolchain (`programs/asm/`).

</details>

#### Phase 7 - NoraLang Compiler

<details>
<summary> Click to expand checklist </summary>

- [x] Create an independent source file storage along with universal helper methods for other layers to deal with the raw source string (`common/`: `source_file.hpp` & `source_file.cpp`).
- [x] Set diagnostic classifications and data structures for stored diagnostics (`common/`: `diagnostics.hpp` & `diagnostics.cpp`).
- [x] Define lexical token kinds, lazy zero-copy token metadata structures, and formatting helpers (`lexer/token.hpp`).
- [x] Construct a streaming (pull-based), zero-copy lexer with radix literal scanning and error reporting (`lexer/`: `lexer.hpp` & `lexer.cpp`).
- [x] Lay out payload, node and arena data structures for the data-oriented flat-arena AST (`parser/`: `ast.hpp` & `ast.cpp`).
- [x] Construct a hybrid recursive-descent + pratt LL(2) parser to integrate with the streaming lexer (`parser/`: `parser.hpp` & `parser.cpp`).
- [x] Set type definitions, TypeTable and associated helper methods for semantic analysis (`sema/`: `types.hpp` & `types.cpp`).
- [x] Define SymbolTable, with scope and symbol tracking and storage, symbol resolution hash-maps and relevant helper methods (`sema/`: `symbol_table.hpp` & `symbol_table.cpp`).
- [x] Finalize the two-pass, data-oriented, strictly-typed semantic analyzer tailored specifically to bare metal RV32I and NORAlite's hardware architecture (`sema/`: `analyzer.hpp` & `analyzer.cpp`).

</details>

## Repository Structure

```
riscv-stack(noralite)/
├── rtl/                  # Synthesizable Verilog hardware
│   ├── gates/            # Primitive & multi-bit logic gates
│   ├── alu/              # Adders, barrel shifter, and 32-bit ALU
│   ├── memory/           # DFF, registers, register file, and Program Counter
│   ├── core/             # CPU datapath, decoder, LSU, and branch unit
│   └── soc/              # ROM, RAM, address decoder, MMIO, and top-level SoC
│
├── tb/                   # Verilog testbenches mirroring rtl/
│   ├── gates/
│   ├── alu/
│   ├── memory/
│   ├── core/
│   └── soc/
│
├── src/                  # Software toolchain & OS
│   ├── assembler/        # Custom RV32I Assembler (diagnostics, isa, frontend, backend, io)
│   ├── compiler/         # Compiler for custom language (noralang)
│   └── os/               # Future goal: Dedicated OS for NORAlite SoC, written in NoraLang
│
├── tests/                # C++ toolchain test suites
│   └── assembler/        # Unit & golden encoding tests (test_isa, test_frontend, test_end_to_end)
│
├── programs/             # RV32I assembly programs & SoC integration firmware
├── custom_env/           # Minimal bare-metal riscv-tests environment header
├── scripts/              # Automated RV32I compliance & verification runner
├── CMakeLists.txt        # C++20 toolchain & CTest build configuration
├── Makefile              # Hardware RTL build & simulation pipeline
└── README.md             # Full-stack architecture & roadmap

```

## License

© 2026 | Licensed under the [MIT License](LICENSE).
