"""Run each Source mutation in a fresh copy. Require the expected failure."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PY = "python/kilix_embed_pane/"
# file, unique expression, replacement, test to run, required failure fragment
CASES = [
    (PY + "control.py", "int(data.get('cell_width') or window.cell_width)", "window.cell_width",
     "test_python.EngineTests.test_resize_takes_the_engines_cell_size", "AssertionError"),
    (PY + "kepmap.py", "self._cells_offset, self._dirty_offset, self._combining_offset\n",
     "h['cells_offset'], h['dirty_offset'], h['combining_offset']\n",
     "test_python.MapTests.test_layout_is_the_one_checked_at_open", "struct.error"),
    (PY + "kepmap.py", "h['combining_len'] > self._combining_capacity", "h['combining_len'] > h['combining_capacity']",
     "test_python.MapTests.test_layout_is_the_one_checked_at_open", "struct.error"),
    (PY + "kepmap.py", "            cells = tuple(", "            self.last_frames = h['frames']\n            cells = tuple(",
     "test_python.MapTests.test_frame_not_consumed_when_decoding_fails", "AssertionError: unexpectedly None"),
    ("src/source_map.c", "__builtin_mul_overflow(cell_bytes, (uint64_t)sizeof(kep_cell), &cell_bytes)",
     "((cell_bytes *= sizeof(kep_cell)), 0)", "build/test_source", "CHECK(!m && err == KEP_ERR_FORMAT)"),
    ("src/source_map.c", "if (overflow || memcmp(", "if ((overflow && 0) || memcmp(",
     "build/test_source", "CHECK(!m && err == KEP_ERR_FORMAT)"),
]


def main():
    for name, before, after, test, fragment in CASES:
        with tempfile.TemporaryDirectory(prefix="source-control-") as temp:
            dst = Path(temp)
            for tree in ("src", "include", "tests", "python"):
                shutil.copytree(ROOT / tree, dst / tree, ignore=shutil.ignore_patterns("__pycache__"))
            shutil.copyfile(ROOT / "Makefile", dst / "Makefile")
            source = dst / name
            original = source.read_text()
            if original.count(before) != 1:
                raise RuntimeError(f"{name}: expected one mutation site for {before!r}")
            source.write_text(original.replace(before, after))
            if test.startswith("build/"):
                subprocess.run(["make", "-s", "BUILD=build", test], cwd=dst, check=True)
                run = subprocess.run([test], cwd=dst, capture_output=True, text=True)
            else:
                run = subprocess.run([sys.executable, "-I", "-B", "-m", "unittest", "discover", "-s", "tests",
                                      "-p", "test_python.py", "-k", test.split(".")[-1]],
                                     cwd=dst, capture_output=True, text=True)
                if "Ran 1 test" not in run.stderr:
                    raise RuntimeError(f"{test}: did not run exactly one test: {run.stderr[-2000:]}")
            if run.returncode == 0 or fragment not in run.stderr:
                raise RuntimeError(f"{name}: unexpected outcome {run.returncode}: {run.stderr[-2000:]}")
            print(f"{name}: {after.strip()[:48]!r} caught by {test.split('.')[-1]}", flush=True)


if __name__ == "__main__":
    main()
