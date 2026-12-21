#!/usr/bin/env python3
import argparse
import re
import struct
import subprocess
from pathlib import Path

RISCV_TESTS_DIR = Path("third_party/riscv-tests/isa/rv32ui")
MACROS_DIR = Path("third_party/riscv-tests/isa/macros/scalar")
CUSTOM_ENV_DIR = Path("custom_env")
ASM_BIN = Path("build/asm/nora-asm")
SIM_BIN = Path("build/rtl/tb_noralite_soc.vvp")
OUT_DIR = Path("build/riscv_tests")

TIERS = {
    1: [
        "add",
        "sub",
        "addi",
        "and",
        "andi",
        "or",
        "ori",
        "xor",
        "xori",
        "slt",
        "slti",
        "sltu",
        "sltiu",
        "lui",
        "auipc",
    ],
    2: ["sll", "slli", "srl", "srli", "sra", "srai"],
    3: ["beq", "bne", "blt", "bge", "bltu", "bgeu", "jal", "jalr", "simple"],
    4: ["lw", "lh", "lhu", "lb", "lbu", "sw", "sh", "sb"],
}


def split_statements(raw_text: str) -> list[str]:
    clean_lines = []
    for raw_line in raw_text.splitlines():
        line = raw_line.split("#", 1)[0]
        for stmt in line.split(";"):
            stmt = stmt.strip()
            if not stmt:
                continue
            if ":" in stmt and not stmt.startswith("."):
                label, rest = stmt.split(":", 1)
                clean_lines.append(f"{label.strip()}:")
                if rest.strip():
                    clean_lines.append(rest.strip())
            else:
                clean_lines.append(stmt)
    return clean_lines


def resolve_local_labels(lines: list[str]) -> list[str]:
    count = 0
    label_defs: list[tuple[int, str, str]] = []
    resolved = list(lines)

    for idx, line in enumerate(resolved):
        if line.endswith(":") and line[:-1].isdigit():
            digit = line[:-1]
            unique = f"_L{digit}_{count}"
            count += 1
            resolved[idx] = f"{unique}:"
            label_defs.append((idx, digit, unique))

    def replace_ref(match: re.Match, cur_idx: int) -> str:
        digit, direction = match.group(1), match.group(2)
        if direction == "b":
            matches = [
                u
                for d_idx, d_dig, u in label_defs
                if d_dig == digit and d_idx < cur_idx
            ]
            return matches[-1] if matches else match.group(0)
        else:
            matches = [
                u
                for d_idx, d_dig, u in label_defs
                if d_dig == digit and d_idx > cur_idx
            ]
            return matches[0] if matches else match.group(0)

    for idx, line in enumerate(resolved):
        if not line.endswith(":"):
            resolved[idx] = re.sub(
                r"\b(\d+)([bf])\b", lambda m: replace_ref(m, idx), line
            )

    return resolved


def eval_operand(op: str) -> str:
    if re.fullmatch(r"x\d+|[a-zA-Z_]\w*|-?\d+\(\w+\)", op):
        return op
    try:
        val = eval(op, {"__builtins__": None}, {}) & 0xFFFFFFFF
        if val >= 0x80000000:
            val -= 0x100000000
        return str(val)
    except Exception:
        return op


def split_imm32(imm: int) -> tuple[int, int]:
    imm &= 0xFFFFFFFF
    if imm >= 0x80000000:
        imm -= 0x100000000
    low = imm & 0xFFF
    if low >= 0x800:
        low -= 0x1000
    high = ((imm - low) >> 12) & 0xFFFFF
    return high, low


def is_int_literal(token: str) -> bool:
    try:
        int(token, 0)
        return True
    except ValueError:
        return False


def build_artifacts(lines: list[str]) -> tuple[str, list[str]]:
    intermediate: list[str | tuple[str, str, str]] = []
    symbol_map: dict[str, int] = {}
    dmem_bytes = bytearray()
    section = "text"
    pc = 0

    for line in lines:
        if line.startswith("."):
            parts = line.split(None, 1)
            directive = parts[0]
            arg_str = parts[1] if len(parts) > 1 else ""

            if directive == ".text":
                section = "text"
            elif directive == ".data":
                section = "data"
            elif section == "data":
                if directive == ".align":
                    align = 1 << int(arg_str.strip(), 0)
                    while len(dmem_bytes) % align != 0:
                        dmem_bytes.append(0)
                elif directive == ".word":
                    for item in arg_str.split(","):
                        val = int(eval_operand(item.strip()), 0) & 0xFFFFFFFF
                        dmem_bytes.extend(struct.pack("<I", val))
                elif directive == ".half":
                    for item in arg_str.split(","):
                        val = int(eval_operand(item.strip()), 0) & 0xFFFF
                        dmem_bytes.extend(struct.pack("<H", val))
                elif directive == ".byte":
                    for item in arg_str.split(","):
                        val = int(eval_operand(item.strip()), 0) & 0xFF
                        dmem_bytes.append(val)
            continue

        if line.endswith(":"):
            lbl = line[:-1]
            if section == "data":
                symbol_map[lbl] = len(dmem_bytes)
            else:
                symbol_map[lbl] = pc
                intermediate.append(line)
            continue

        if section == "data":
            continue

        parts = line.split(None, 1)
        mnemonic = parts[0]
        ops = (
            [eval_operand(o.strip()) for o in parts[1].split(",")]
            if len(parts) > 1
            else []
        )

        if mnemonic == "nop":
            intermediate.append("    addi x0, x0, 0")
            pc += 4
        elif mnemonic == "mv":
            intermediate.append(f"    addi {ops[0]}, {ops[1]}, 0")
            pc += 4
        elif mnemonic == "j":
            intermediate.append(f"    jal x0, {ops[0]}")
            pc += 4
        elif mnemonic == "jr":
            imm = ops[1] if len(ops) > 1 else "0"
            intermediate.append(f"    jalr x0, {imm}({ops[0]})")
            pc += 4
        elif mnemonic == "jalr" and len(ops) == 3:
            intermediate.append(f"    jalr {ops[0]}, {ops[2]}({ops[1]})")
            pc += 4
        elif mnemonic == "beqz":
            intermediate.append(f"    beq {ops[0]}, x0, {ops[1]}")
            pc += 4
        elif mnemonic == "bnez":
            intermediate.append(f"    bne {ops[0]}, x0, {ops[1]}")
            pc += 4
        elif (
            mnemonic in ("sll", "srl", "sra")
            and len(ops) == 3
            and is_int_literal(ops[2])
        ):
            intermediate.append(f"    {mnemonic}i {ops[0]}, {ops[1]}, {ops[2]}")
            pc += 4
        elif mnemonic == "li":
            imm = int(ops[1], 0)
            if -2048 <= imm <= 2047:
                intermediate.append(f"    addi {ops[0]}, x0, {imm}")
                pc += 4
            else:
                high, low = split_imm32(imm)
                intermediate.append(f"    lui {ops[0]}, {high}")
                pc += 4
                if low != 0:
                    intermediate.append(f"    addi {ops[0]}, {ops[0]}, {low}")
                    pc += 4
        elif mnemonic in ("la", "lla"):
            intermediate.append(("LA", ops[0], ops[1]))
            pc += 8
        else:
            intermediate.append(f"    {mnemonic} {', '.join(ops)}")
            pc += 4

    out_lines = []
    for item in intermediate:
        if isinstance(item, tuple) and item[0] == "LA":
            _, rd, expr = item
            addr_expr = re.sub(
                r"\b[a-zA-Z_]\w*\b",
                lambda m: (
                    str(symbol_map[m.group(0)])
                    if m.group(0) in symbol_map
                    else m.group(0)
                ),
                expr,
            )
            addr = eval(addr_expr, {"__builtins__": None}, {}) & 0xFFFFFFFF
            high, low = split_imm32(addr)
            out_lines.append(f"    lui {rd}, {high}")
            out_lines.append(f"    addi {rd}, {rd}, {low}")
        else:
            out_lines.append(item)

    while len(dmem_bytes) % 4 != 0:
        dmem_bytes.append(0)
    dmem_words = [
        f"{struct.unpack('<I', dmem_bytes[i:i+4])[0]:08x}"
        for i in range(0, len(dmem_bytes), 4)
    ]

    return "\n".join(out_lines) + "\n", dmem_words


def run_test(name: str) -> bool:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    src_file = RISCV_TESTS_DIR / f"{name}.S"
    s_file = OUT_DIR / f"{name}.s"
    hex_file = OUT_DIR / f"{name}.hex"
    dmem_file = OUT_DIR / f"{name}_dmem.hex"

    cpp = subprocess.run(
        [
            "riscv64-unknown-elf-gcc",
            "-E",
            "-P",
            "-D__riscv_xlen=32",
            f"-I{CUSTOM_ENV_DIR}",
            f"-I{MACROS_DIR}",
            str(src_file),
        ],
        capture_output=True,
        text=True,
    )
    if cpp.returncode != 0:
        print(f"[CPP_ERR ] {name}: {cpp.stderr.strip()}")
        return False

    lines = resolve_local_labels(split_statements(cpp.stdout))
    asm_text, dmem_words = build_artifacts(lines)
    s_file.write_text(asm_text)

    asm = subprocess.run(
        [str(ASM_BIN), str(s_file), "-o", str(hex_file)], capture_output=True, text=True
    )
    if asm.returncode != 0:
        err = asm.stderr.strip() or asm.stdout.strip()
        print(f"[ASM_ERR ] {name}: {err}")
        return False

    sim_cmd = ["vvp", str(SIM_BIN), f"+HEX={hex_file}", "+CHECK_RISCV"]
    if dmem_words:
        dmem_file.write_text("\n".join(dmem_words) + "\n")
        sim_cmd.append(f"+DMEM={dmem_file}")

    try:
        sim = subprocess.run(sim_cmd, capture_output=True, text=True, timeout=5)
    except subprocess.TimeoutExpired:
        print(f"[TIMEOUT ] {name}")
        return False

    if sim.returncode == 0 and "PASS:" in sim.stdout:
        cycles_match = re.search(r"halted in (\d+) cycles", sim.stdout)
        cycles = f" ({cycles_match.group(1)} cycles)" if cycles_match else ""
        print(f"[PASS    ] {name}{cycles}")
        return True

    fail_lines = [l for l in sim.stdout.splitlines() if "FAIL" in l]
    reason = fail_lines[0] if fail_lines else sim.stdout.strip()
    print(f"[FAIL    ] {name}: {reason}")
    return False


def main():
    parser = argparse.ArgumentParser(
        description="Run official rv32ui tests on NORAlite."
    )
    parser.add_argument("--test", help="Run a single test by name (e.g., lw)")
    parser.add_argument(
        "--tier", type=int, choices=[1, 2, 3, 4], help="Run a specific tier (1-4)"
    )
    args = parser.parse_args()

    if args.test:
        tests = [args.test]
    elif args.tier:
        tests = TIERS[args.tier]
    else:
        tests = TIERS[1] + TIERS[2] + TIERS[3] + TIERS[4]

    passed = sum(1 for t in tests if run_test(t))
    print("-" * 45)
    print(f"Summary: {passed}/{len(tests)} tests passed")


if __name__ == "__main__":
    main()
