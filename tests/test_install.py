#!/usr/bin/env python3
"""NumPlay Studio's install straight to the calculator (customize/install.js, over usb.js).

- tests/install/check.js, with tests/saves/fake_calculator.js (its flash real, answering as Epsilon's and Upsilon's
  DFU code does, and restarting as Epsilon 26.4.1 does: its files back to its defaults, on USB again only once
  plugged in again): installs on every model and software, beside other apps, refusals that write nothing, the
  cable pulled at every transfer, each time every app listed whole and the install done again keeping the others,
  the files waited for with no time limit, owed when the page is closed first and put back the next time, and
  tests/install/calculator.js on fake calculators;
- customize/ld/eadk.o is customize/ld/eadk.s assembled (tools/eadk.sh);
- with nwlink (NumWorks' linker, NWLINK): install.js's link script with nwlink's own eadk.o links NumPlay.nwa to
  the byte as `nwlink nwa-bin` does, and our eadk.o has the symbols nwlink's has;
- with NumPlay.nwa and the ARM emulator: linked with our eadk.o, NumPlay shows what it shows linked by nwlink.

Usage: test_install.py [build/compiled/NumPlay.nwa]
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
LD = os.path.join(ROOT, "customize", "ld")
NWLINK = os.environ.get("NWLINK", "nwlink")

# test apps: a header, a name, an icon, code, read-only data of a size, and .data
APP = """  .syntax unified
  .cpu cortex-m7
  .thumb
  .section .rodata.eadk_app_name,"a"
  .asciz "{name}"
  .section .rodata.eadk_api_level,"a"
  .align 2
  .word 0
  .section .rodata.eadk_app_icon,"a"
  .byte 1, 2, 3, 4, 5, 6, 7, 8, 9, 10
  .section .text.main,"ax",%progbits
  .global main
  .type main, %function
  .thumb_func
main:
  ldr r0, =blob
  ldr r1, =value
  ldr r0, [r1]
  bx lr
  .section .rodata.blob,"a"
blob:
  .set i, 0
  .rept {size} / 4
  .word (i * 2654435761) & 0xFFFFFFFF
  .set i, i + 1
  .endr
  .section .data.value,"aw"
  .align 2
value:
  .word 0x12345678
"""


def run(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if r.returncode:
        raise SystemExit(f"{' '.join(cmd)}:\n{r.stdout}{r.stderr}")
    return r.stdout


def sections(obj, tmp):
    """an object's global symbols and its sections' bytes"""
    syms = run(["arm-none-eabi-nm", "-g", obj])
    out = []
    for s in (".text", ".data", ".bss", ".ARM.attributes"):
        b = os.path.join(tmp, "s.bin")
        run(["arm-none-eabi-objcopy", "-O", "binary", "--only-section=" + s, obj, b])
        out.append(open(b, "rb").read())
    return syms, out


def nwlink_eadk():
    """nwlink's own eadk.o, from its package (it isn't a file there: a buffer in dist/index.js), or None"""
    exe = shutil.which(NWLINK.split()[0])
    if not exe:
        return None
    d = os.path.dirname(os.path.realpath(exe))
    for _ in range(4):
        js = os.path.join(d, "dist", "index.js")
        if os.path.exists(js) and os.path.exists(os.path.join(d, "package.json")):
            m = re.search(r'exports=\{type:"Buffer",data:(\[[0-9,]+\])\}', open(js).read())
            return bytes(json.loads(m.group(1))) if m else None
        d = os.path.dirname(d)
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("nwa", nargs="?", help="NumPlay.nwa, for the links compared")
    a = ap.parse_args()
    failed = 0
    with tempfile.TemporaryDirectory() as tmp:
        # the start code is its source
        built = os.path.join(tmp, "eadk.o")
        run(["sh", os.path.join(ROOT, "tools", "eadk.sh"), built])
        if sections(built, tmp) != sections(os.path.join(LD, "eadk.o"), tmp):
            print("FAIL customize/ld/eadk.o isn't eadk.s assembled: run tools/eadk.sh", flush=True)
            failed += 1
        else:
            print("customize/ld/eadk.o is eadk.s assembled", flush=True)

        # the installs, on the fake calculator
        apps = os.path.join(tmp, "apps")
        os.mkdir(apps)
        for file, name, size in (("small", "NumPlay", 100000), ("big", "NumPlay", 900000), ("Matrices", "Matrices", 100000)):
            src = os.path.join(apps, file + ".s")
            open(src, "w").write(APP.format(name=name, size=size))
            run(["arm-none-eabi-as", "-mcpu=cortex-m7", "-mthumb", src, "-o", os.path.join(apps, file + ".nwa")])
        r = subprocess.run(["node", os.path.join(ROOT, "tests", "install", "check.js"), apps])
        failed += r.returncode != 0

        # NumWorks' own link
        theirs = nwlink_eadk()
        if not a.nwa:
            print("(no NumPlay.nwa: links not compared)", flush=True)
        elif theirs is None:
            print(f"(no nwlink ({NWLINK}): links not compared)", flush=True)
        else:
            failed += compare(a.nwa, theirs, tmp)
    if failed:
        print(f"{failed} failed", flush=True)
        sys.exit(1)


def compare(nwa, theirs, tmp):
    failed = 0
    open(os.path.join(tmp, "nw_eadk.o"), "wb").write(theirs)
    ours, nw = (run(["arm-none-eabi-nm", "-g", "--defined-only", "--format=just-symbols", o]).split() for o in (os.path.join(LD, "eadk.o"), os.path.join(tmp, "nw_eadk.o")))
    if set(ours) != set(nw):
        print(f"FAIL eadk.o's symbols: ours alone {sorted(set(ours) - set(nw))}, nwlink's alone {sorted(set(nw) - set(ours))}", flush=True)
        failed += 1
    else:
        print(f"our eadk.o has nwlink's {len(nw)} symbols", flush=True)
    at, end, ram, ram_end, tramp = 0x90200000, 0x903F0000, 0x24010000, 0x24030000, 0x90020038
    script = os.path.join(ROOT, "tests", "install", "link.js")
    for name, eadk in (("nwlink's eadk.o", os.path.join(tmp, "nw_eadk.o")), ("ours", os.path.join(LD, "eadk.o"))):
        out = os.path.join(tmp, "ours.bin")
        run(["node", script, nwa, out, eadk, hex(at), hex(end), hex(ram), hex(ram_end), hex(tramp)])
        if eadk.endswith("nw_eadk.o"):
            nw_bin = os.path.join(tmp, "nwlink.bin")
            run(NWLINK.split() + ["nwa-bin", nwa, nw_bin, "--flash-start", hex(at), "--flash-length", str(end - at),
                                  "--ram-start", hex(ram), "--ram-length", str(ram_end - ram), "--trampoline-start", hex(tramp)])
            same = open(out, "rb").read() == open(nw_bin, "rb").read()
            print(("" if same else "FAIL ") + f"install.js's link script with {name}: " + ("the same bytes as nwlink nwa-bin" if same else "not nwlink's bytes"), flush=True)
            failed += not same
    # in the emulator: the same screen, linked either way
    shots = {}
    for how, nwlink in (("nwlink", NWLINK.split()[0]), ("ours", os.path.join(ROOT, "tests", "install", "nwlink.js"))):
        d = os.path.join(tmp, "emu-" + how)
        os.mkdir(d)
        run([sys.executable, os.path.join(ROOT, "tools", "emu.py"), nwa, "--ms", "1200", "--shots", "1000", "--out", d, "--nwlink", nwlink])
        png = os.path.join(d, "shot_001000.png")
        shots[how] = open(png, "rb").read() if os.path.exists(png) else None
    same = shots["ours"] is not None and shots["ours"] == shots["nwlink"]
    print(("" if same else "FAIL ") + "NumPlay linked with our eadk.o in the emulator: " + ("the screen it shows linked by nwlink" if same else "not the same screen"), flush=True)
    return failed + (not same)


if __name__ == "__main__":
    main()
