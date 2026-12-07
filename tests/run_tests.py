"""Build in a temporary directory and verify handlers plus console output."""
from pathlib import Path
import subprocess
import tempfile
import sys

ROOT = Path(__file__).resolve().parents[1]
FLAGS = ["-std=c99", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]


def run(*args, **kwargs):
    return subprocess.run(args, text=True, capture_output=True, check=True, **kwargs)


with tempfile.TemporaryDirectory(prefix="postscript-tests-") as directory:
    app = str(Path(directory) / "interpreter.exe")
    tests = str(Path(directory) / "test_graphics.exe")
    run("gcc", *FLAGS, "-DGRAPHICS_HEADLESS", str(ROOT / "main.c"),
        str(ROOT / "window.c"), "-o", app)
    run("gcc", *FLAGS, "-DGRAPHICS_HEADLESS", str(ROOT / "tests/test_graphics.c"),
        str(ROOT / "window.c"), "-o", tests)
    result = run(tests)
    assert result.stdout.endswith("Graphics tests passed.\n"), result.stdout
    assert "Comparison and stack self-tests passed." in run(app, "--test").stdout
    demo = run(app, "--graphics", input=(
        "% graphics smoke test\nnewpath\n-12.5 80.25 moveto\n"
        "100 200 lineto stroke showpage\nquit\n"
    ))
    traces = ["[Graphics]" + line.split("[Graphics]", 1)[1]
              for line in demo.stdout.splitlines() if "[Graphics]" in line]
    assert traces == [
        "[Graphics] newpath", "[Graphics] moveto (-12.50, 80.25)",
        "[Graphics] lineto (100.00, 200.00)", "[Graphics] stroke",
        "[Graphics] showpage",
    ], demo.stdout
    assert demo.stderr == "", demo.stderr
    recovery = run(app, "--graphics", input=(
        "1 moveto showpage\n2 moveto\nshowpage\nquit\n"
    ))
    assert "require two operands" in recovery.stderr, recovery.stderr
    assert "[Graphics] moveto (1.00, 2.00)" in recovery.stdout
    assert recovery.stdout.count("[Graphics] showpage") == 1
    comparison = run(app, input="2 lt 3\nquit\n")
    assert "comparison> true\n" in comparison.stdout, comparison.stdout
    if sys.platform == "win32":
        native = str(Path(directory) / "native.exe")
        viewer_tests = str(Path(directory) / "test_window.exe")
        run("gcc", *FLAGS, str(ROOT / "main.c"), str(ROOT / "window.c"),
            "-o", native, "-lgdi32", "-luser32")
        run("gcc", *FLAGS, str(ROOT / "tests/test_window.c"),
            "-o", viewer_tests, "-lgdi32", "-luser32")
        assert "Viewer tests passed." in run(viewer_tests).stdout
        assert "Comparison self-tests passed." in run(native, "--test").stdout
        print("PASS: native Windows build, GDI pixels, clipping, resizing, window lifecycle.")
    print("PASS: retained paths, capacity, validation, exact traces, prompt recovery, comparison regression.")
