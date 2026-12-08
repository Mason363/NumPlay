#!/usr/bin/env python3
"""On/Off turns the screen off, in an app: python3 tools/onoff.py [--kit] app.nwa|app.o [...]

The app's calls to eadk_keyboard_scan, eadk_event_get and eadk_timing_millis go to tools/onoff.c's instead, which is
linked in (ld -r). --kit: the kit's base.o (each section kept apart, tools/kit_base.ld). Done already: left as is."""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
HOOK = {"eadk_keyboard_scan": "np_onoff_scan", "eadk_event_get": "np_onoff_event",
        "eadk_timing_millis": "np_onoff_millis"}
CFLAGS = ["-std=gnu11", "-Os", "-mthumb", "-mcpu=cortex-m7", "-mfloat-abi=hard", "-mfpu=fpv5-sp-d16",
          "-ffunction-sections", "-fdata-sections", "-fno-asynchronous-unwind-tables", "-Wall", "-Wextra"]


def tool(name):
    return os.environ.get("NP_ARM_PREFIX", "arm-none-eabi-") + name


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.exit("onoff: %s failed:\n%s" % (" ".join(cmd), r.stdout + r.stderr))
    return r.stdout


def hook_object(d):
    o = os.path.join(d, "onoff.o")
    if not os.path.exists(o):
        run([tool("gcc")] + CFLAGS + ["-c", os.path.join(HERE, "onoff.c"), "-o", o])
    return o


def process(path, kit=False, tmp=None):
    """True when the hook was put in"""
    defined = {l.split()[-1] for l in run([tool("nm"), "--defined-only", path]).splitlines() if l.strip()}
    if "np_onoff_scan" in defined:
        return False
    with tempfile.TemporaryDirectory() as t:
        d = tmp or t
        renamed, out = os.path.join(t, "renamed.o"), os.path.join(t, "out.o")
        run([tool("objcopy")] + [a for k, v in HOOK.items() for a in ("--redefine-sym", f"{k}={v}")] + [path, renamed])
        script = ["--unique", "-T", os.path.join(HERE, "kit_base.ld")] if kit else []
        run([tool("ld"), "-r", "-z", "noexecstack"] + script + [renamed, hook_object(d), "-o", out])
        shutil.copyfile(out, path)
    return True


if __name__ == "__main__":
    args = sys.argv[1:]
    kit = "--kit" in args
    paths = [a for a in args if a != "--kit"]
    if not paths:
        sys.exit(__doc__)
    with tempfile.TemporaryDirectory() as d:
        for p in paths:
            process(p, kit, d)
