"""Own a loopback-only OpenOCD process; access running-target SRAM via SWD."""
from collections import deque
from pathlib import Path
import shutil
import socket
import subprocess
import threading
import time


def find_openocd():
    found = shutil.which("openocd")
    if found:
        return found
    roots = [Path("D:/Espressif/tools/openocd-esp32"), Path("C:/Espressif/tools/openocd-esp32")]
    for root in roots:
        matches = sorted(root.glob("*/openocd-esp32/bin/openocd.exe"), reverse=True)
        if matches:
            return str(matches[0])
    return ""


class OpenOCD:
    def __init__(self, executable):
        self.executable = Path(executable)
        self.process = self.sock = None
        self.logs = deque(maxlen=40)
        self.pending = b""

    def _drain(self, stream):
        for line in stream:
            self.logs.append(line.rstrip())

    def open(self):
        if not self.executable.is_file():
            raise FileNotFoundError("请选择 openocd.exe。")
        scripts = self.executable.parent.parent / "share/openocd/scripts"
        if not (scripts / "target/stm32f1x.cfg").is_file():
            raise FileNotFoundError("缺少 OpenOCD scripts/target/stm32f1x.cfg。")
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1", 0))
            port = reserve.getsockname()[1]
        args = [str(self.executable), "-s", str(scripts), "-c", "bindto 127.0.0.1",
                "-c", f"tcl_port {port}", "-c", "telnet_port disabled", "-c", "gdb_port disabled",
                "-f", "interface/stlink.cfg", "-c", "transport select swd",
                "-f", "target/stm32f1x.cfg", "-c", "adapter speed 1000", "-c", "init"]
        self.process = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                        text=True, encoding="utf-8", errors="replace",
                                        creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        threading.Thread(target=self._drain, args=(self.process.stdout,), daemon=True).start()
        try:
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                if self.process.poll() is not None:
                    raise RuntimeError("OpenOCD 启动失败：\n" + "\n".join(self.logs))
                try:
                    self.sock = socket.create_connection(("127.0.0.1", port), timeout=0.3)
                    self.sock.settimeout(2)
                    return
                except OSError:
                    time.sleep(0.1)
            raise TimeoutError("ST-Link 连接超时，请退出 Keil 调试并检查 SWD 接线。\n" + "\n".join(self.logs))
        except Exception:
            self.close()
            raise

    def rpc(self, script):
        if not self.sock or self.process.poll() is not None:
            raise ConnectionError("OpenOCD 未连接。")
        wrapper = ('if {[catch {' + script + '} _r]} {format "ERR:%s" $_r} '
                   'else {format "OK:%s" $_r}')
        self.sock.sendall(wrapper.encode("ascii") + b"\x1a")
        while b"\x1a" not in self.pending:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise ConnectionError("OpenOCD 连接已断开。")
            self.pending += chunk
            if len(self.pending) > 65536:
                raise RuntimeError("OpenOCD 回复超出上限。")
        reply, self.pending = self.pending.split(b"\x1a", 1)
        value = reply.decode("utf-8", errors="replace")
        if not value.startswith("OK:"):
            raise RuntimeError("SWD 访问失败：" + value)
        return value[3:]

    def read(self, address, count):
        values = self.rpc(f"read_memory {address:#x} 32 {count}")
        return [int(v, 0) for v in values.strip().split()]

    def write(self, address, words):
        values = " ".join(f"{word & 0xFFFFFFFF:#x}" for word in words)
        self.rpc(f"write_memory {address:#x} 32 {{{values}}}")

    def close(self):
        if self.sock:
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None
        if self.process:
            if self.process.poll() is None:
                self.process.terminate()
                try:
                    self.process.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    self.process.kill()
                    self.process.wait(timeout=2)
            self.process = None
