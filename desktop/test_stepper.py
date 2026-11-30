"""Compile and execute the actual stepper driver with mock GPIO, no hardware."""
from pathlib import Path
import subprocess
import tempfile
import unittest
from test_window_motion import GCC, ROOT


class StepperFirmwareTests(unittest.TestCase):
    @unittest.skipUnless(GCC, "Host GCC not installed")
    def test_real_c_stepper_speed(self):
        with tempfile.TemporaryDirectory() as directory:
            exe = Path(directory) / "stepper_test.exe"
            subprocess.run([GCC, "-std=c99", "-Wall", "-Wextra", "-Werror",
                            "-I" + str(ROOT / "firmware/tests/stubs"),
                            "-I" + str(ROOT / "firmware/Driver"),
                            str(ROOT / "firmware/Driver/stepper.c"),
                            str(ROOT / "firmware/tests/stepper_test.c"), "-o", str(exe)],
                           check=True, capture_output=True, text=True)
            result = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
            self.assertIn("endpoints, wrap OK", result.stdout)


if __name__ == "__main__":
    unittest.main()
