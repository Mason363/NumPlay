#!/usr/bin/env python3
"""An app's .data kept inside its size: python3 tools/nwa_data.py app.nwa [...]

The installer puts the first values of .data after _eadk_app_end, past the size the app declares, and Epsilon 26.4.1
loses those bytes (Mason363/NumPlay#556, #568): the variables start wrong and the app resets the calculator. Here the
.data bytes, with their relocations, are copied into .rodata, inside the app's size, and main puts them back first
(eadk's _start runs nothing else before main). Apps without .data, or done already, are left as they are."""
import os
import struct
import subprocess
import sys
import tempfile

SHT_SYMTAB, SHT_REL, SHT_RELA = 2, 9, 4
SHF_ALLOC = 2
R_ARM_ABS32, R_ARM_TARGET1 = 2, 38

MERGE = "SECTIONS { .data : { *(.data) *(.data.*) } }\n"
MAIN = """    .syntax unified
    .thumb
    .eabi_attribute 28, 3   @ (no floats passed: links with either float ABI)
    .section .text.np_data_main, "ax", %progbits
    .global main
    .type main, %function
    .thumb_func
main:
    ldr r0, =__np_data_ram
    ldr r1, =__np_data_rom
    ldr r2, =__np_data_rom_end
1:  cmp r1, r2
    bhs 2f
    ldrb r3, [r1], #1
    strb r3, [r0], #1
    b 1b
2:  movs r0, #0
    movs r1, #0
    b.w __np_data_main
    .pool
"""


class Elf:
    def __init__(self, path):
        self.b = bytearray(open(path, "rb").read())
        assert self.b[:4] == b"\x7fELF" and self.b[4] == 1 and self.b[5] == 1, path + ": not a 32-bit little-endian ELF"
        self.shoff, = struct.unpack_from("<I", self.b, 32)
        self.shentsize, self.shnum, self.shstrndx = struct.unpack_from("<HHH", self.b, 46)
        self.sh = [list(struct.unpack_from("<10I", self.b, self.shoff + i * 40)) for i in range(self.shnum)]

    def name(self, i):
        strtab = self.sh[self.shstrndx]
        o = strtab[4] + self.sh[i][0]
        return self.b[o:self.b.index(b"\0", o)].decode()

    def data(self, i):
        h = self.sh[i]
        return bytes(self.b[h[4]:h[4] + h[5]])

    def find(self, name):
        return [i for i in range(self.shnum) if self.name(i) == name]

    def symbols(self):
        """(index, name, offset of the entry) of each symbol"""
        st = next(i for i in range(self.shnum) if self.sh[i][1] == SHT_SYMTAB)
        strtab = self.sh[self.sh[st][6]]
        out = []
        for k in range(self.sh[st][5] // 16):
            at = self.sh[st][4] + k * 16
            n, = struct.unpack_from("<I", self.b, at)
            o = strtab[4] + n
            out.append((k, self.b[o:self.b.index(b"\0", o)].decode(), at))
        return out


def data_sections(e):
    return [i for i in range(e.shnum) if (e.name(i) == ".data" or e.name(i).startswith(".data.")) and e.sh[i][5]]


def tool(name):
    return os.environ.get("NP_ARM_PREFIX", "arm-none-eabi-") + name


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.exit("nwa_data: %s failed:\n%s" % (" ".join(cmd), r.stdout + r.stderr))


def process(path):
    e = Elf(path)
    names = {n for _, n, _ in e.symbols()}
    if not data_sections(e) or "__np_data_rom" in names:
        return None
    if "main" not in names:
        sys.exit("nwa_data: %s has .data but no main" % path)
    with tempfile.TemporaryDirectory() as t:
        ld, s, o, merged, out = (os.path.join(t, n) for n in ("merge.ld", "main.s", "main.o", "merged.o", "out.o"))
        open(ld, "w").write(MERGE)
        open(s, "w").write(MAIN)
        run([tool("as"), "-mthumb", "-mcpu=cortex-m7", s, "-o", o])
        run([tool("objcopy"), "--redefine-sym", "main=__np_data_main", path, merged])
        run([tool("ld"), "-r", "-T", ld, merged, o, "-o", out])
        e = Elf(out)
    d = e.find(".data")
    assert len(d) == 1 and data_sections(e) == d, "nwa_data: .data not merged into one section"
    d = d[0]
    rels = [i for i in range(e.shnum) if e.sh[i][1] in (SHT_REL, SHT_RELA) and e.sh[i][7] == d]
    assert len(rels) <= 1, "nwa_data: .data has more than one relocation section"
    for r in rels:
        ent = 8 if e.sh[r][1] == SHT_REL else 12
        for k in range(0, e.sh[r][5], ent):
            info, = struct.unpack_from("<I", e.b, e.sh[r][4] + k + 4)
            if info & 255 not in (R_ARM_ABS32, R_ARM_TARGET1):
                sys.exit("nwa_data: %s: a relocation of type %d in .data, which can't be copied" % (path, info & 255))
    size, align = e.sh[d][5], e.sh[d][8]

    # the copy and its relocations, then the section names, then the section headers, at the end of the file
    def append(blob, a=4):
        e.b += b"\0" * (-len(e.b) % a)
        at = len(e.b)
        e.b += blob
        return at

    strtab = e.data(e.shstrndx)
    rom_name, rel_name = len(strtab), len(strtab) + len(".rodata.np_data\0")
    strtab += b".rodata.np_data\0"
    for r in rels:
        strtab += (b".rel" if e.sh[r][1] == SHT_REL else b".rela") + b".rodata.np_data\0"
    rom = e.shnum
    e.sh.append([rom_name, 1, SHF_ALLOC, 0, append(e.data(d), max(align, 4)), size, 0, 0, align, 0])
    for r in rels:
        h = list(e.sh[r])
        h[0], h[4], h[7] = rel_name, append(e.data(r)), rom
        e.sh.append(h)
    e.sh[e.shstrndx][4], e.sh[e.shstrndx][5] = append(strtab, 1), len(strtab)
    # the symbols main.s asks for: the start of .data, and of its copy and the copy's end
    want = {"__np_data_ram": (d, 0), "__np_data_rom": (rom, 0), "__np_data_rom_end": (rom, size)}
    for _, n, at in e.symbols():
        if n in want:
            shndx, value = want.pop(n)
            struct.pack_into("<I", e.b, at + 4, value)
            struct.pack_into("<H", e.b, at + 14, shndx)
    assert not want, "nwa_data: main's symbols missing"
    shoff = append(b"".join(struct.pack("<10I", *h) for h in e.sh))
    struct.pack_into("<I", e.b, 32, shoff)
    struct.pack_into("<H", e.b, 48, len(e.sh))
    open(path, "wb").write(e.b)
    return size


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for p in sys.argv[1:]:
        n = process(p)
        if n is not None:
            print("%s: %d bytes of .data kept inside the app" % (os.path.basename(p), n))
