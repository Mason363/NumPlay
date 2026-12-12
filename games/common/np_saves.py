"""np_saves.h's script read in Python, for games' tests: lines(path) gives its saves, name to bytes."""
import base64
import os


def lz_unpack(data, size):
    """np_lz.h's unpacker."""
    out, i = bytearray(), 0
    while i < len(data):
        flags = data[i]
        i += 1
        for b in range(8):
            if i >= len(data):
                break
            if flags >> b & 1:
                out.append(data[i])
                i += 1
            else:
                dist = (data[i] | (data[i + 1] & 15) << 8) + 1
                for _ in range((data[i + 1] >> 4) + 3):
                    out.append(out[-dist])
                i += 2
    if len(out) != size:
        raise ValueError(f"unpacked {len(out)} bytes, expected {size}")
    return bytes(out)


def lines(path):
    """The saves in a script: "#>name:base64" as they are, "#=name:size:base64" packed; {} without the script."""
    out = {}
    if not os.path.exists(path):
        return out
    for line in open(path, "rb").read().strip(b"\0").decode("latin-1").split("\n"):
        if line.startswith("#>"):
            name, _, data = line[2:].partition(":")
            out[name] = base64.b64decode(data)
        elif line.startswith("#="):
            name, _, rest = line[2:].partition(":")
            size, _, data = rest.partition(":")
            out[name] = lz_unpack(base64.b64decode(data), int(size))
    return out
