"""Generate the orbit lookup and the spacecraft icon."""
import math
from pathlib import Path
from PIL import Image, ImageDraw

src = Path(__file__).resolve().parents[1] / "src"
values = [round(math.sin(math.tau * i / 1024) * 16384) for i in range(1025)]
rows = [", ".join(map(str, values[i:i + 16])) for i in range(0, len(values), 16)]
(src / "assets.c").write_text('#include "game.h"\nconst int16_t sh_sine[1025] = {\n    ' + ",\n    ".join(rows) + "\n};\n", encoding="utf-8")
icon = Image.new("RGBA", (220, 224))
draw = ImageDraw.Draw(icon)
draw.rounded_rectangle((0, 0, 219, 223), 32, fill="#07121b")
draw.arc((32, 34, 188, 190), 15, 320, fill="#306c74", width=10)
draw.arc((53, 55, 167, 169), 55, 270, fill="#1e3d4c", width=8)
draw.polygon([(174, 48), (156, 100), (142, 73), (114, 59)], fill="#78f3db")
draw.ellipse((100, 102, 120, 122), fill="#f3f8ff")
icon.resize((55, 56), Image.Resampling.LANCZOS).save(src / "icon.png")
