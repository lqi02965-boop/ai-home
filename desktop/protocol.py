"""SWD mailbox ABI. No UART/pyserial and no cloud dependencies."""
from dataclasses import dataclass
from pathlib import Path
import re
import time

MAGIC, VERSION, WORDS = 0x4149484D, 4, 32


class CommandRejected(RuntimeError):
    """A rejected command is not a transport failure."""
    def __init__(self, code):
        self.code = code
        reasons = {1: "指令不支持", 2: "参数无效", 3: "主机心跳过期",
                   4: "舵机正在动作或停止中", 5: "禁止重复开/关窗，或起点未知，请确认关窗基准"}
        super().__init__(f"设备拒绝指令，错误码 {code}：{reasons.get(code, '未知错误')}。")


def mailbox_address(map_path):
    text = Path(map_path).read_text(encoding="utf-8", errors="replace")
    match = re.search(r"^\s*g_desktop_mailbox\s+(0x[0-9a-fA-F]+)\s+Data\s+128\b", text, re.M)
    if not match:
        raise ValueError("map 中找不到桌面控制邮箱，请先编译桌面模式固件。")
    address = int(match[1], 16)
    if address % 4 or not 0x20000000 <= address <= 0x20005000 - WORDS * 4:
        raise ValueError("邮箱地址不在 STM32F103 的 SRAM 范围内。")
    return address


@dataclass(frozen=True)
class State:
    words: tuple

    @property
    def uptime(self):
        return self.words[4]

    @property
    def leds(self):
        return self.words[11]

    @property
    def sensor_age(self):
        return ((self.uptime - self.words[22]) & 0xFFFFFFFF) / 1000


class Mailbox:
    def __init__(self, memory, address):
        self.memory, self.address = memory, address

    def read(self):
        for _ in range(12):
            words = tuple(self.memory.read(self.address, WORDS))
            if len(words) != WORDS or words[:3] != (MAGIC, VERSION, WORDS * 4):
                raise RuntimeError("固件/地址不匹配：请烧录与所选 map 同一次构建的桌面模式固件。")
            seq = self.memory.read(self.address + 12, 1)[0]
            if words[3] == seq and not seq & 1:
                return State(words)
            time.sleep(0.005)
        raise RuntimeError("状态快照持续忙，未发送控制指令。")

    def heartbeat(self, value):
        self.memory.write(self.address + 23 * 4, [value & 0xFFFFFFFF])

    def command(self, opcode, arg0=0, arg1=0, timeout=1.5):
        limits = {0: (0, 0), 1: (3, 1), 2: (1, 100),
                  4: (2, 0), 5: (0, 0), 6: (0, 0), 7: (1, 0), 8: (1000, 1000), 9: (1, 0),
                  10: (100, 0)}
        if (opcode not in limits or not isinstance(arg0, int) or not isinstance(arg1, int)
                or not 0 <= arg0 <= limits[opcode][0] or not 0 <= arg1 <= limits[opcode][1]):
            raise ValueError("无效控制参数，未写入设备。")
        if (opcode == 8 and (arg0 < 100 or arg1 < 100)) or (opcode == 9 and arg0 != 1):
            raise ValueError("无效校准参数，未写入设备。")
        if opcode == 10 and arg0 < 10:
            raise ValueError("窗帘速度须为 10～100%，未写入设备。")
        before = self.read()
        if before.words[7] != before.words[5]:
            raise RuntimeError("设备有未确认指令，拒绝覆盖；请复位后重新连接。")
        seq = (before.words[5] + 1) & 0xFFFFFFFF
        self.memory.write(self.address + 8 * 4, [opcode, arg0, arg1])
        self.memory.write(self.address + 7 * 4, [seq])  # commit LAST
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            after = self.read()
            if ((after.uptime - before.uptime) & 0xFFFFFFFF) > 0x7FFFFFFF:
                raise RuntimeError("执行期间设备复位，结果未知；不会自动重发。")
            if after.words[5] == seq:
                if after.words[6]:
                    raise CommandRejected(after.words[6])
                return after
            time.sleep(0.025)
        raise TimeoutError("指令确认超时，结果未知；停止控制且不自动重发。")
