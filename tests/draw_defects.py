"""Run each Draw mutation in a fresh copy. Require the expected assertion."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
# file, unique expression, replacement, required failing assertion fragment
CASES = [
    ("draw.c", "width / r->cell_width", "width / r->cell_height", "cols == 3"),
    ("draw.c", "(state->cursor.visible && state->cursor.y == y)",
     "(0 && state->cursor.visible && state->cursor.y == y)", "damaged == 3"),
    ("draw.c", "state->blink_on != blink_on", "0 && state->blink_on != blink_on", "damaged == 1"),
    ("draw.c", "|| row[x].extra", "|| 0", "damaged == 1"),
    ("draw_cells.c", "wide ? cw * 2 : cw", "wide ? cw : cw", "pixels[7] == fg"),
    ("draw_cells.c", "j <= count", "j < count", "pixels[9] == fg"),
    ("draw_cells.c", "if (c->attrs & KEP_ATTR_DIM)", "if (0 && (c->attrs & KEP_ATTR_DIM))", "0xff5d768f"),
    ("draw_cells.c", "if (!y || y == t.height - 1)", "if (1 || !y || y == t.height - 1)", "STRIDE+1] == bg"),
    ("render_system.c", "*pixel = mix(*pixel, fg, alpha)", "*pixel = mix(*pixel, fg, alpha * 0)", "ink > 0"),
    ("render_neuronte.c", "tile.height, ch, fg", "tile.height, ch, fg & 0xffffff", "ink > 0"),
]


def main():
    sdk = os.environ["NEURONTE_SDK"]
    for name, before, after, assertion in CASES:
        with tempfile.TemporaryDirectory(prefix="draw-control-") as temp:
            dst = Path(temp)
            for tree in ("src", "include", "tests"):
                shutil.copytree(ROOT / tree, dst / tree)
            shutil.copyfile(ROOT / "Makefile", dst / "Makefile")
            source = dst / "src" / name
            original = source.read_text()
            if original.count(before) != 1:
                raise RuntimeError(f"{name}: expected one mutation site")
            source.write_text(original.replace(before, after))
            subprocess.run(["make", "-s", "BUILD=build", "SYSTEM_FONT=1",
                            f"NEURONTE_SDK={sdk}", "build/test_draw"], cwd=dst, check=True)
            run = subprocess.run(["build/test_draw"], cwd=dst, capture_output=True, text=True)
            if run.returncode != 1 or assertion not in run.stderr:
                raise RuntimeError(f"{name}: unexpected outcome {run.returncode}: {run.stderr}")
            print(f"{name}: caught at {run.stderr.strip()}", flush=True)


if __name__ == "__main__":
    main()
