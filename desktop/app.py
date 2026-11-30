"""AIHome offline desktop controller. Python standard library only."""
from pathlib import Path
import queue
import secrets
import threading
import time
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from protocol import Mailbox, mailbox_address, CommandRejected
from transport import OpenOCD, find_openocd

ROOT = Path(__file__).resolve().parent.parent


class Controller:
    """All hardware I/O stays on one worker; Tk never blocks on SWD."""
    def __init__(self):
        self.requests, self.events = queue.Queue(), queue.Queue()
        self.memory = self.mailbox = None
        self.last_uptime = self.last_progress = None
        self.beat = secrets.randbelow(0xFFFFFFFE) + 1
        threading.Thread(target=self.run, daemon=True).start()

    def disconnect(self, orderly=True):
        if self.mailbox and orderly:
            try:
                self.mailbox.command(5)
            except Exception:
                self.events.put(("log", "停机回执未确认；断连后固件将在 3 秒心跳超时后停止电机/PWM。"))
        if self.memory:
            self.memory.close()
        self.memory = self.mailbox = None
        self.events.put(("offline", None))

    def poll(self):
        self.beat = (self.beat + 1) & 0xFFFFFFFF
        self.mailbox.heartbeat(self.beat)
        state = self.mailbox.read()
        if self.last_uptime is not None:
            delta = (state.uptime - self.last_uptime) & 0xFFFFFFFF
            if delta > 0x7FFFFFFF:
                raise RuntimeError("检测到设备复位，请重新连接。")
            if delta:
                self.last_progress = time.monotonic()
            elif time.monotonic() - self.last_progress > 1.5:
                raise RuntimeError("MCU 未运行或已被调试器暂停；控制已禁用。")
        self.last_uptime = state.uptime
        self.events.put(("state", state))

    def run(self):
        while True:
            try:
                task = self.requests.get(timeout=0.25)
            except queue.Empty:
                task = ("poll",)
            try:
                if task[0] == "connect":
                    address = mailbox_address(task[2])
                    self.memory = OpenOCD(task[1])
                    self.memory.open()
                    self.mailbox = Mailbox(self.memory, address)
                    # Read-only liveness check BEFORE enabling controls / sending commands.
                    first = self.mailbox.read()
                    time.sleep(0.15)
                    second = self.mailbox.read()
                    if first.uptime == second.uptime:
                        raise RuntimeError("MCU 未运行；请先退出 Keil 调试，确保程序正常运行。")
                    self.last_uptime = second.uptime
                    self.last_progress = time.monotonic()
                    self.poll()
                    self.events.put(("online", f"SWD 已连接 · 邮箱 {address:#010x} · 不经过云端"))
                elif task[0] == "disconnect":
                    self.disconnect()
                elif task[0] == "quit":
                    self.disconnect()
                    self.events.put(("closed", None))
                    return
                elif task[0] == "command" and self.mailbox:
                    self.poll()
                    self.mailbox.command(*task[1:])
                    self.events.put(("log", f"设备已确认：指令 {task[1:]}"))
                    self.poll()
                    self.events.put(("done", None))
                elif task[0] == "poll" and self.mailbox:
                    self.poll()
            except CommandRejected as error:
                self.events.put(("log", str(error)))
                self.events.put(("done", None))
                try:
                    self.poll()
                except Exception as failure:
                    self.events.put(("error", str(failure)))
                    self.disconnect(orderly=False)
            except Exception as error:
                self.events.put(("error", str(error)))
                # Never retry unknown-outcome commands; allow firmware watchdog to stop motion.
                self.disconnect(orderly=False)


class App(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("AI小智 · ST-Link 离线控制台")
        self.geometry(f"850x{min(760, self.winfo_screenheight() - 100)}")
        self.minsize(750, 500)
        self.controller = Controller()
        self.connected = self.busy = self.closing = False
        self.state = None
        self.calibration_seen = None
        self.curtain_speed_seen = None
        self.curtain_speed = tk.IntVar(value=50)
        self.curtain_hint = tk.StringVar(value="窗帘速度尚未回读（默认 50%）")
        self.controls, self.motor_controls, self.window_controls, self.stop_controls = [], [], [], []
        self.calibration_controls = []
        self.open_ms, self.close_ms = tk.IntVar(value=450), tk.IntVar(value=500)
        self.window_hint = tk.StringVar(value="起点未知：先手动建立关窗基准")
        self.status = tk.StringVar(value="未连接 · 不使用 COM 串口")
        self.sensor = tk.StringVar(value="温度 -- ℃     湿度 -- %RH")
        self.detail = tk.StringVar(value="尚无设备状态")
        self.ocd = tk.StringVar(value=find_openocd())
        self.map_path = tk.StringVar(value=str(ROOT / "firmware/Project/Listings/stm32_driver.map"))
        self.motors = tk.BooleanVar(value=False)
        self.speed, self.direction = tk.IntVar(value=30), tk.StringVar(value="正转")
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure("TButton", padding=(10, 7))
        style.configure("Title.TLabel", font=("Microsoft YaHei UI", 18, "bold"))
        footer = ttk.Frame(self, padding=(16, 8))
        footer.pack(side="bottom", fill="x")
        self.button(footer, "停止全部电机 / 关闭全部灯光", lambda: self.send(5), stop=True).pack(fill="x")
        container = ttk.Frame(self)
        container.pack(fill="both", expand=True)
        canvas = tk.Canvas(container, highlightthickness=0)
        scrollbar = ttk.Scrollbar(container, orient="vertical", command=canvas.yview)
        scrollbar.pack(side="right", fill="y")
        canvas.pack(side="left", fill="both", expand=True)
        canvas.configure(yscrollcommand=scrollbar.set)
        frame = ttk.Frame(canvas, padding=16)
        item = canvas.create_window((0, 0), window=frame, anchor="nw")
        frame.bind("<Configure>", lambda event: canvas.configure(scrollregion=canvas.bbox("all")))
        canvas.bind("<Configure>", lambda event: canvas.itemconfigure(item, width=event.width))
        self.bind("<MouseWheel>", lambda event: canvas.yview_scroll(-int(event.delta / 120), "units"))
        ttk.Label(frame, text="AI小智 / 本地硬件控制", style="Title.TLabel").pack(anchor="w")
        ttk.Label(frame, textvariable=self.status).pack(anchor="w", pady=(4, 12))
        config = ttk.LabelFrame(frame, text="ST-Link · SWD 通道", padding=10)
        config.pack(fill="x")
        self.file_row(config, "OpenOCD", self.ocd, "选择 openocd.exe")
        self.file_row(config, "固件 map", self.map_path, "选择对应构建的 map")
        row = ttk.Frame(config)
        row.pack(fill="x", pady=4)
        self.connect_btn = ttk.Button(row, text="连接 ST-Link", command=self.connect)
        self.connect_btn.pack(side="left")
        self.disconnect_btn = ttk.Button(row, text="停机并断开", command=self.disconnect, state="disabled")
        self.disconnect_btn.pack(side="left", padx=8)
        ttk.Label(row, text="请先退出 Keil 调试；不会自动烧录/复位/运行 MCU").pack(side="left")
        sensors = ttk.LabelFrame(frame, text="设备回读", padding=10)
        sensors.pack(fill="x", pady=10)
        ttk.Label(sensors, textvariable=self.sensor, font=("Microsoft YaHei UI", 16)).pack(anchor="w")
        ttk.Label(sensors, textvariable=self.detail, wraplength=760).pack(anchor="w", pady=4)
        lights = ttk.LabelFrame(frame, text="灯光 · PB5 / PB6 / PB7 / PB8", padding=10)
        lights.pack(fill="x")
        self.light_labels = []
        for i, name in enumerate(("客厅", "厨房", "浴室", "卧室")):
            cell = ttk.Frame(lights)
            cell.pack(side="left", expand=True)
            label = ttk.Label(cell, text=f"{name} · --")
            label.pack()
            self.light_labels.append((label, name))
            self.button(cell, "开灯", lambda i=i: self.send(1, i, 1)).pack(side="left")
            self.button(cell, "关灯", lambda i=i: self.send(1, i, 0)).pack(side="left")
        window = ttk.LabelFrame(frame, text="360°舵机 · PA6（限时正反转，无角度/到位反馈）", padding=10)
        window.pack(fill="x", pady=10)
        for label, opening in (("开窗（450ms）", 1), ("关窗（500ms）", 0)):
            button = ttk.Button(window, text=label, command=lambda opening=opening: self.send(7, opening))
            self.window_controls.append(button)
            button.pack(side="left", padx=(0, 8))
        self.button(window, "停止舵机", lambda: self.send(6), stop=True).pack(side="left")
        # Put calibration on separate rows; never start motion when editing values.
        calibration = ttk.LabelFrame(frame, text="开窗状态 / 往返偏移校准（仅保存到本次上电）", padding=10)
        calibration.pack(fill="x", pady=(0, 10))
        ttk.Label(calibration, textvariable=self.window_hint, wraplength=760).pack(anchor="w")
        ref = ttk.Button(calibration, text="已手动关好，确认关窗起点", command=self.confirm_closed)
        ref.pack(anchor="w", pady=5)
        self.calibration_controls.append(ref)
        row = ttk.Frame(calibration)
        row.pack(fill="x")
        ttk.Label(row, text="开窗 ms").pack(side="left")
        ttk.Spinbox(row, from_=100, to=1000, increment=5, width=6, textvariable=self.open_ms).pack(side="left", padx=5)
        ttk.Label(row, text="关窗 ms").pack(side="left")
        ttk.Spinbox(row, from_=100, to=1000, increment=5, width=6, textvariable=self.close_ms).pack(side="left", padx=5)
        apply_times = ttk.Button(row, text="应用时长（不转动）", command=self.calibrate_times)
        apply_times.pack(side="left", padx=5)
        self.calibration_controls.append(apply_times)
        motor = ttk.LabelFrame(frame, text="电机控制（已接线，需手动解锁测试）", padding=10)
        motor.pack(fill="x")
        ttk.Checkbutton(motor, text="我已检查接线，启用风扇和窗帘按钮", variable=self.motors,
                        command=self.update_controls).pack(anchor="w")
        row = ttk.Frame(motor)
        row.pack(fill="x", pady=5)
        ttk.Label(row, text="窗帘").pack(side="left")
        for label, value in (("开帘", 0), ("关帘", 1), ("暂停", 2)):
            self.button(row, label, lambda value=value: self.send(4, value),
                        motor=value != 2, stop=value == 2).pack(side="left", padx=5)
        row = ttk.Frame(motor)
        row.pack(fill="x", pady=5)
        ttk.Label(row, text="窗帘速度 %").pack(side="left")
        ttk.Spinbox(row, from_=10, to=100, increment=10, width=5,
                    textvariable=self.curtain_speed).pack(side="left", padx=6)
        self.curtain_apply = self.button(row, "应用窗帘速度", self.apply_curtain_speed, motor=True)
        self.curtain_apply.pack(side="left", padx=6)
        ttk.Label(row, textvariable=self.curtain_hint).pack(side="left")
        row = ttk.Frame(motor)
        row.pack(fill="x", pady=5)
        ttk.Label(row, text="风扇 PWM %").pack(side="left")
        ttk.Spinbox(row, from_=0, to=100, width=5, textvariable=self.speed).pack(side="left", padx=6)
        ttk.Combobox(row, values=("正转", "反转"), textvariable=self.direction,
                     state="readonly", width=6).pack(side="left")
        self.button(row, "应用速度/方向", self.fan, motor=True).pack(side="left", padx=8)
        self.button(row, "停风扇", lambda: self.send(2, 1, 0), motor=True).pack(side="left")
        ttk.Label(frame, text="断连超过 3 秒：固件停止风扇、窗帘及舵机 PWM；不等于切断电源。\n"
                             "360°舵机只能估算位置：开/关交替；中断后需重新确认关窗基准。").pack(anchor="w")
        self.log_box = tk.Text(frame, height=5, state="disabled", wrap="word")
        self.log_box.pack(fill="both", expand=True, pady=(8, 0))
        self.protocol("WM_DELETE_WINDOW", self.close)
        self.update_controls()
        self.after(80, self.events)

    def file_row(self, parent, label, variable, title):
        row = ttk.Frame(parent)
        row.pack(fill="x", pady=3)
        ttk.Label(row, text=label, width=10).pack(side="left")
        ttk.Entry(row, textvariable=variable).pack(side="left", fill="x", expand=True)
        def browse():
            path = filedialog.askopenfilename(title=title)
            if path:
                variable.set(path)
        ttk.Button(row, text="浏览", command=browse).pack(side="left", padx=(6, 0))

    def button(self, parent, text, callback, motor=False, stop=False):
        button = ttk.Button(parent, text=text, command=callback)
        (self.stop_controls if stop else self.motor_controls if motor else self.controls).append(button)
        return button

    def update_controls(self):
        ready = self.connected and not self.busy and not self.closing
        for button in self.controls:
            button.configure(state="normal" if ready else "disabled")
        for button in self.motor_controls:
            button.configure(state="normal" if ready and self.motors.get() else "disabled")
        window_idle = self.state is not None and self.state.words[26] == 0
        position = self.state.words[28] if self.state is not None else 0
        for button, required in zip(self.window_controls, (1, 2)):
            button.configure(state="normal" if ready and window_idle and position == required else "disabled")
        for button in self.calibration_controls:
            button.configure(state="normal" if ready and window_idle else "disabled")
        for button in self.stop_controls:
            button.configure(state="normal" if self.connected and not self.closing else "disabled")
        self.connect_btn.configure(state="disabled" if self.connected or self.busy or self.closing else "normal")
        self.disconnect_btn.configure(state="normal" if ready else "disabled")

    def connect(self):
        self.busy = True
        self.status.set("正在连接 ST-Link…")
        self.update_controls()
        self.controller.requests.put(("connect", self.ocd.get(), self.map_path.get()))

    def disconnect(self):
        self.busy = True
        self.update_controls()
        self.controller.requests.put(("disconnect",))

    def send(self, opcode, arg0=0, arg1=0):
        stopping = opcode in (5, 6) or (opcode == 4 and arg0 == 2)
        if not self.connected or (self.busy and not stopping) or self.closing:
            return
        self.busy = True
        self.update_controls()
        self.controller.requests.put(("command", opcode, arg0, arg1))

    def fan(self):
        try:
            speed = self.speed.get()
            if not 0 <= speed <= 100:
                raise ValueError()
        except (ValueError, tk.TclError):
            messagebox.showerror("参数错误", "速度必须为 0～100 的整数。")
            return
        self.send(2, int(self.direction.get() == "正转"), speed)

    def confirm_closed(self):
        if messagebox.askyesno("确认关窗基准", "这不会驱动舵机，也不是自动回零。\n"
                               "请先断开舵机电源或脱离机构，将机构移至关窗基准；勿强扭舵机轴。\n"
                               "恢复供电并确认机构已关好后，再选择“是”。"):
            self.send(9, 1)

    def apply_curtain_speed(self):
        try:
            speed = self.curtain_speed.get()
            if not 10 <= speed <= 100:
                raise ValueError()
        except (ValueError, tk.TclError):
            messagebox.showerror("参数错误", "窗帘速度必须为 10～100 的整数；需要停机请点“暂停”。")
            return
        self.send(10, speed)

    def calibrate_times(self):
        try:
            opening, closing = self.open_ms.get(), self.close_ms.get()
            if not (100 <= opening <= 1000 and 100 <= closing <= 1000):
                raise ValueError()
        except (ValueError, tk.TclError):
            messagebox.showerror("校准参数错误", "开窗和关窗时长均须为 100～1000ms 的整数。")
            return
        self.send(8, opening, closing)

    def log(self, text):
        self.log_box.configure(state="normal")
        self.log_box.insert("end", time.strftime("%H:%M:%S ") + text + "\n")
        self.log_box.see("end")
        self.log_box.configure(state="disabled")

    def render(self, state):
        self.state = state
        w = state.words
        self.curtain_hint.set(f"已应用 {w[31]}%（档位，非实测转速）")
        if w[31] != self.curtain_speed_seen:
            self.curtain_speed.set(w[31])
            self.curtain_speed_seen = w[31]
        if w[18]:
            quality = "" if w[21] == 0 and state.sensor_age < 5 else "（保留旧值/采集异常）"
            self.sensor.set(f"温度 {w[19]/10:.1f} ℃     湿度 {w[20]/10:.1f} %RH {quality}")
        else:
            self.sensor.set(f"温度 -- ℃     湿度 -- %RH（尚未成功读取，状态码 {w[21]}）")
        motion = {0: "停止", 1: "开窗方向", 2: "关窗方向", 3: "制动中"}.get(w[26], "未知")
        position = {0: "未知，请重新建立关窗基准", 1: "估计已关，仅允许开窗", 2: "估计已开，仅允许关窗"}.get(w[28], "未知")
        self.window_hint.set(f"位置：{position} · 当前开窗 {w[29]}ms / 关窗 {w[30]}ms")
        times = (w[29], w[30])
        if times != self.calibration_seen:
            self.open_ms.set(w[29])
            self.close_ms.set(w[30])
            self.calibration_seen = times
        for button, name, duration in zip(self.window_controls, ("开窗", "关窗"), times):
            button.configure(text=f"{name}（{duration}ms）")
        self.detail.set(f"运行 {w[4]/1000:.1f}s · 风扇 {w[14]}% / {'正转' if w[13] else '反转'} · "
                        f"舵机 {motion} / 剩余 {w[27]}ms / PWM {'开' if w[25] else '关'} · "
                        f"窗帘 {w[16]}% {'运动中' if w[17] else '停止'} / 速度档位 {w[31]}%" +
                        (" · 断连保护已触发" if w[24] else ""))
        for i, (label, name) in enumerate(self.light_labels):
            label.configure(text=f"{name} · {'已开' if state.leds & (1 << i) else '已关'}")

    def events(self):
        try:
            while True:
                kind, value = self.controller.events.get_nowait()
                if kind == "closed":
                    self.destroy()
                    return
                if kind == "online":
                    self.connected, self.busy = True, False
                    self.status.set(value)
                    self.log(value)
                elif kind == "offline":
                    self.connected = self.busy = False
                    self.status.set("已断开 · 上次读数仅供参考")
                elif kind == "done":
                    self.busy = False
                elif kind == "state":
                    self.render(value)
                elif kind in ("error", "log"):
                    self.log(value)
                    if kind == "error":
                        self.sensor.set("设备离线 / 状态未知，请查看下方错误信息")
                self.update_controls()
        except queue.Empty:
            pass
        self.after(80, self.events)

    def close(self):
        if self.closing:
            return
        self.closing = True
        self.status.set("正在停机并释放 ST-Link…")
        self.update_controls()
        self.controller.requests.put(("quit",))


if __name__ == "__main__":
    App().mainloop()
