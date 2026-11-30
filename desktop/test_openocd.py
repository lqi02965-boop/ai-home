"""Real Tcl RPC integration with no adapter, no target, and no hardware access."""
import socket
import subprocess
import time
import unittest

from transport import OpenOCD, find_openocd


class OpenOCDIntegrationTests(unittest.TestCase):
    @unittest.skipUnless(find_openocd(), "OpenOCD not installed")
    def test_real_tcl_rpc_and_error(self):
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        rpc = OpenOCD(find_openocd())
        # noinit: do not configure or claim an adapter/target.
        rpc.process = subprocess.Popen(
            [str(rpc.executable), "-c", "noinit", "-c", "bindto 127.0.0.1",
             "-c", f"tcl_port {port}", "-c", "telnet_port disabled", "-c", "gdb_port disabled"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        try:
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                try:
                    rpc.sock = socket.create_connection(("127.0.0.1", port), timeout=0.2)
                    rpc.sock.settimeout(2)
                    break
                except OSError:
                    time.sleep(0.05)
            self.assertIsNotNone(rpc.sock, "OpenOCD Tcl server failed to start")
            self.assertEqual(rpc.rpc("expr {6 * 7}"), "42")
            with self.assertRaisesRegex(RuntimeError, "test_failure"):
                rpc.rpc("error test_failure")
        finally:
            rpc.close()


if __name__ == "__main__":
    unittest.main()
