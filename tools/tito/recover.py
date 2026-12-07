"""Extract and statically compile Tito's embedded DarkBASIC program to C11.

No Windows executable is run. The generated code uses host-independent cell
indices; guest pointers, x86 instructions and Windows DLLs are not retained.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

from opcodes import OPS


def extract(exe):
    raw = Path(exe).read_bytes()
    if raw[:2] != b"MZ":
        raise ValueError("Not a DOS/PE executable")
    pe = struct.unpack_from("<I", raw, 0x3c)[0]
    if raw[pe:pe+4] != b"PE\0\0":
        raise ValueError("Not a PE executable")
    section_count, optional_size = struct.unpack_from("<H12xH", raw, pe+6)
    section_table = pe+24+optional_size
    overlay = max(sum(struct.unpack_from("<II", raw, section_table+i*40+16))
                  for i in range(section_count))
    path_size = struct.unpack_from("<I", raw, overlay)[0]
    if path_size > 1024:
        raise ValueError("Invalid DarkBASIC archive path")
    pos = overlay+4+path_size
    size = struct.unpack_from("<I", raw, pos)[0]
    data = raw[pos+4:pos+4+size]
    if len(data) != size or size < 4096:
        raise ValueError("Truncated DarkBASIC program")
    h = struct.unpack_from("<12I", data)
    if h[:5] != (1, 1024, 1127, 1132, 65):
        raise ValueError("Unsupported program layout; expected supplied Tito v1.02")
    ints = struct.unpack_from(f"<{h[2]-h[1]}i", data, h[1]*4)
    floats = struct.unpack_from(f"<{h[3]-h[2]}I", data, h[2]*4)
    off, strings = h[3]*4, []
    for _ in range(h[4]):
        end = data.index(0, off)
        strings.append(data[off:end].decode("cp1252"))
        off = end+1
    candidates = []
    for start in range((off+3)&~3, min(off+512, len(data)), 4):
        if (len(data)-start)%8:
            continue
        count = (len(data)-start)//8
        words = struct.unpack_from(f"<{count}I", data, start)
        lines = struct.unpack_from(f"<{count}I", data, start+count*4)
        mapped = lines[:-1] if lines[-1] == 0 else lines
        if words[0] == 1501 and lines[0] and all(a <= b for a,b in zip(mapped,mapped[1:])):
            candidates.append((words, lines))
    if len(candidates) != 1:
        raise ValueError("Cannot identify code and source-line arrays")
    words, lines = candidates[0]
    instructions, pc = [], 0
    while pc < len(words):
        op = words[pc]
        if op == 0 and pc == len(words)-1:
            break
        if op not in OPS:
            raise ValueError(f"Unknown opcode {op} at word {pc}, source line {lines[pc]}")
        argc, name = OPS[op]
        args = words[pc+1:pc+1+argc]
        if len(args) != argc:
            raise ValueError("Truncated instruction")
        instructions.append(dict(pc=pc, line=lines[pc], op=op, name=name, args=args))
        pc += argc+1
    starts = {i["pc"] for i in instructions}
    for ins in instructions:
        for operand in ins["args"]:
            if operand >= 37000 and operand-37000 not in starts:
                raise ValueError(f"Branch to non-instruction word {operand-37000}")
            if operand < 10000:
                raise ValueError(f"Unexpected untagged operand {operand} at {ins['pc']}")
    return dict(sha256=hashlib.sha256(raw).hexdigest(), ints=ints,
                float_bits=floats, strings=strings, word_count=len(words),
                instructions=instructions)


def generate(program, output):
    output.mkdir(parents=True, exist_ok=True)
    lines = ["/* Generated from the local game executable. Do not edit. */",
             '#include "tito_runtime.h"',
             "void tito_program_init(Tito *t) {", "    tito_reset(t);"]
    for i, value in enumerate(program["ints"]):
        lines.append(f"    t->cells[{9000+i}].u = UINT32_C({value & 0xffffffff});")
    for i, value in enumerate(program["float_bits"]):
        lines.append(f"    t->cells[{11000+i}].u = UINT32_C({value});")
    for i, value in enumerate(program["strings"]):
        lines.append(f"    tito_set_string(t, {13000+i}, {json.dumps(value)});")
    lines += ["}", "", "void tito_program_step(Tito *t, unsigned budget) {",
              "    while (budget-- && !t->halted && !t->yielded) {", "        switch (t->pc) {"]
    listing = []
    for ins in program["instructions"]:
        pc, op, a = ins["pc"], ins["op"], ins["args"]
        next_pc = pc+len(a)+1
        cell = lambda n: str(a[n]-10000)
        u = lambda n: f"t->cells[{cell(n)}].u"
        si = lambda n: f"tito_i(t, {cell(n)})"
        fl = lambda n: f"tito_f(t, {cell(n)})"
        text = lambda n: f"tito_string(t, {cell(n)})"
        lines += [f"        case {pc}: /* original line {ins['line']}: {ins['name']} */",
                  f"            t->source_line = {ins['line']};", f"            t->pc = {next_pc};"]
        statement = None
        if op == 1:
            statement = f"if (!{u(0)}) t->pc = {a[1]-37000};"
        elif op in (2,42):
            statement = f"t->pc = {a[0]-37000};"
        elif op == 41:
            statement = f"tito_call(t, {a[0]-37000}, {next_pc});"
        elif op == 43:
            statement = "tito_return(t);"
        elif op == 7:
            statement = (f"{u(0)} += {u(2)}; if (({si(2)} > 0 && {si(0)} > {si(1)}) || "
                         f"({si(2)} < 0 && {si(0)} < {si(1)})) t->pc = {a[3]-37000};")
        elif op == 8:
            statement = f"t->pc = {a[1]-37000};"
        elif op in (71,81,91,101,111,113,115,119,123,124):
            operator = {71:'*',81:'+',91:'-',101:'==',111:'>',113:'>=',115:'<',119:'!=',123:'&',124:'|'}[op]
            get = u if op in (71,81,91,123,124) else si
            statement = f"{u(0)} = (uint32_t)({get(1)} {operator} {get(2)});"
        elif op == 151:
            statement = f"{u(0)} = {u(1)};"
        elif op == 153:
            statement = f"tito_set_string(t, {cell(0)}, {text(1)});"
        elif op in (154,232):
            statement = f"{u(0)} = (uint32_t)tito_to_int({fl(1)});"
        elif op == 155:
            statement = f"tito_set_float(t, {cell(0)}, (float){si(1)});"
        elif op in (64,74):
            expr = f"(float){si(1)} * {fl(2)}" if op == 74 else f"tito_divide(t, (float){si(1)}, {fl(2)})"
            statement = f"tito_set_float(t, {cell(0)}, {expr});"
        elif op == 134:
            statement = f"{u(0)} = {fl(1)} > (float){si(2)};"
        else:
            operands = ", ".join(str(x-10000) for x in a)
            statement = f"tito_command(t, {op}, (const unsigned[]){{{operands or '0'}}});"
        lines += ["            "+statement, "            break;"]
        def operand_text(word):
            if 19000 <= word < 19000+len(program['ints']):
                return str(program['ints'][word-19000])
            if 21000 <= word < 21000+len(program['float_bits']):
                return str(struct.unpack('<f', struct.pack('<I',program['float_bits'][word-21000]))[0])
            if 23000 <= word < 23000+len(program['strings']):
                return repr(program['strings'][word-23000])
            return f"@{word-37000}" if word >= 37000 else f"v{word-10000}"
        listing.append(f"{pc:04d} L{ins['line']:03d} {ins['name']} "+", ".join(map(operand_text,a)))
    lines += ["        default: tito_fail(t, \"Invalid compiled program counter\"); break;", "        }", "    }", "}"]
    (output/"tito_program.c").write_text("\n".join(lines)+"\n", encoding="utf-8")
    (output/"program.txt").write_text("\n".join(listing)+"\n", encoding="utf-8")
    (output/"program.json").write_text(json.dumps(program, indent=2)+"\n", encoding="utf-8")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("exe", type=Path)
    ap.add_argument("--output", type=Path, required=True)
    args = ap.parse_args()
    program = extract(args.exe)
    generate(program, args.output)
    print(f"Compiled {len(program['instructions'])} original instructions to {args.output/'tito_program.c'}")
