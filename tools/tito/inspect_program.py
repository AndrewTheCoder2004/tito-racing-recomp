"""Read-only investigation of the supplied DarkBASIC Classic executable.

Only the interpreter's switch is evaluated under Unicorn; game code and host
imports are never executed. This tool is specific to the supplied engine build.
"""
import argparse
import json
import struct
from pathlib import Path

import capstone
import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EBP


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("exe", type=Path)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--address", type=lambda s: int(s, 0))
    ap.add_argument("--bytes", type=int, default=256)
    args = ap.parse_args()
    pe = pefile.PE(str(args.exe))
    image = pe.get_memory_mapped_image()
    base = pe.OPTIONAL_HEADER.ImageBase
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    if args.address:
        for i in md.disasm(image[args.address-base:args.address-base+args.bytes], args.address):
            print(f"{i.address:08x} {i.mnemonic:8s} {i.op_str}")
        return
    raw = args.exe.read_bytes()
    overlay = pe.get_overlay_data_start_offset()
    name_len = struct.unpack_from("<I", raw, overlay)[0]
    pos = overlay + 4 + name_len
    size = struct.unpack_from("<I", raw, pos)[0]
    data = raw[pos+4:pos+4+size]
    header = struct.unpack_from("<12I", data)
    strings = []
    off = header[3] * 4
    for _ in range(header[4]):
        end = data.index(0, off)
        strings.append(data[off:end].decode("cp1252"))
        off = end + 1
    # The supplied image's arrays and code are DWORD aligned. Locate the
    # equal-sized code/source-line arrays using the monotone source-line map.
    candidates = []
    for start in range((off+3) & ~3, min(len(data), off+512), 4):
        if (len(data)-start) % 8:
            continue
        count = (len(data)-start)//8
        words = struct.unpack_from(f"<{count}I", data, start)
        lines = struct.unpack_from(f"<{count}I", data, start+count*4)
        mapped = lines[:-1] if lines[-1] == 0 else lines
        if words[0] == 1501 and lines[0] > 0 and all(a <= b for a, b in zip(mapped, mapped[1:])):
            candidates.append((start, words, lines))
    if len(candidates) != 1:
        raise ValueError(f"Expected one code/source-map pair, found {len(candidates)}")
    start, words, lines = candidates[0]
    uc = Uc(UC_ARCH_X86, UC_MODE_32)
    uc.mem_map(base, (len(image)+4095) & ~4095)
    uc.mem_write(base, image)
    uc.mem_map(0x10000000, 0x10000)
    frame = 0x10008000
    uc.reg_write(UC_X86_REG_EBP, frame)
    result = []

    def stop_dispatch(u, address, _size, _context):
        if 0x450BF6 <= address <= 0x453294:
            result.append(address)
            u.emu_stop()

    uc.hook_add(UC_HOOK_CODE, stop_dispatch)
    handlers = {}
    for op in sorted(set(w for w in words if 0 < w < 10000)):
        result.clear()
        uc.mem_write(frame-0x318, struct.pack("<I", op))
        uc.emu_start(0x44FD11, 0x453295, count=200)
        if len(result) != 1:
            raise ValueError(f"Cannot resolve dispatch for {op}")
        address = result[0]
        first = next(md.disasm(image[address-base:address-base+8], address))
        target = int(first.op_str, 16) if first.mnemonic == "call" else None
        handlers[str(op)] = {"dispatch": address, "function": target}
    args.output.mkdir(parents=True, exist_ok=True)
    report = dict(header=header, payload_offset=pos+4, payload_size=size,
                  code_offset=start, word_count=len(words), strings=strings,
                  handlers=handlers)
    (args.output/"program.json").write_text(json.dumps(report, indent=2)+"\n")
    numeric = struct.unpack_from(f"<{header[3]}I", data)
    text = []
    for pc, (word, line) in enumerate(zip(words, lines)):
        description = ""
        if 19000 <= word < 19000 + header[2]-1024:
            description = str(struct.unpack("<i", struct.pack("<I", numeric[word-19000+1024]))[0])
        elif 23000 <= word < 23000+len(strings):
            description = repr(strings[word-23000])
        elif str(word) in handlers:
            target = handlers[str(word)]["function"]
            description = f"handler_{target:08x}" if target else "control"
        text.append(f"{pc:04d} L{line:03d} {word:5d} {description}")
    (args.output/"program.txt").write_text("\n".join(text)+"\n")
    disassembly = []
    for op, handler in handlers.items():
        target = handler["function"]
        disassembly.append(f"\nOPCODE {op} {handler}")
        if target:
            for i in md.disasm(image[target-base:target-base+4096], target):
                disassembly.append(f"{i.address:08x} {i.mnemonic:8s} {i.op_str}")
                if i.mnemonic == "ret":
                    break
    (args.output/"handlers.asm").write_text("\n".join(disassembly)+"\n")
    print(f"Recovered {len(words)} words, {len(strings)} strings, {len(handlers)} opcode candidates")
    print(args.output)


if __name__ == "__main__":
    main()
