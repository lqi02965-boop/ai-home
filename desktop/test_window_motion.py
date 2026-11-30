"""Compile and execute the actual firmware window state machine on the host."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
GCC = shutil.which("gcc") or ("D:/keil/mingw64/bin/gcc.exe" if Path("D:/keil/mingw64/bin/gcc.exe").is_file() else None)


class WindowFirmwareTests(unittest.TestCase):
    @unittest.skipUnless(GCC, "Host GCC not installed")
    def test_real_c_state_machine(self):
        with tempfile.TemporaryDirectory() as directory:
            exe = Path(directory) / "window_motion_test.exe"
            subprocess.run([GCC, "-std=c99", "-Wall", "-Wextra", "-Werror",
                            "-I" + str(ROOT / "firmware/tests/stubs"),
                            "-I" + str(ROOT / "firmware/Driver"),
                            str(ROOT / "firmware/Driver/window_motion.c"),
                            str(ROOT / "firmware/tests/window_motion_test.c"), "-o", str(exe)],
                           check=True, capture_output=True, text=True)
            result = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
            self.assertIn("delayed tick OK", result.stdout)


if __name__ == "__main__":
    unittest.main()
