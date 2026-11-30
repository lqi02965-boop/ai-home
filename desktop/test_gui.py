"""Tk smoke checks, no ST-Link access and no simulated hardware connection in app."""
import unittest
import queue
from unittest.mock import patch
from app import App
from protocol import MAGIC, VERSION, State


class GuiTests(unittest.TestCase):
    def setUp(self):
        self.controller_patch = patch("app.Controller")
        fake = self.controller_patch.start().return_value
        fake.requests = queue.Queue()
        fake.events = queue.Queue()
        self.app = App()
        self.app.withdraw()
        self.app.update_idletasks()

    def tearDown(self):
        self.app.controller.requests.put(("quit",))
        self.app.destroy()
        self.controller_patch.stop()

    def test_controls_locked_until_connection_and_arm(self):
        self.assertTrue(all(str(button["state"]) == "disabled" for button in self.app.controls))
        self.app.connected = True
        self.app.update_controls()
        self.assertTrue(all(str(button["state"]) == "normal" for button in self.app.controls))
        self.assertTrue(all(str(button["state"]) == "disabled" for button in self.app.motor_controls))
        self.app.motors.set(True)
        self.app.update_controls()
        self.assertTrue(all(str(button["state"]) == "normal" for button in self.app.motor_controls))
        self.app.busy = True
        self.app.update_controls()
        self.assertTrue(all(str(button["state"]) == "disabled" for button in self.app.controls))

    def test_initial_and_stale_sensor_display(self):
        words = [0] * 32
        words[:3] = [MAGIC, VERSION, 128]
        words[21] = 255
        self.app.render(State(tuple(words)))
        self.assertIn("尚未成功读取", self.app.sensor.get())
        words[18:22] = [1, 256, 600, 1]
        self.app.render(State(tuple(words)))
        self.assertIn("25.6", self.app.sensor.get())
        self.assertIn("保留旧值", self.app.sensor.get())

    def test_send_one_command_then_lock(self):
        self.app.connected = True
        self.app.send(1, 2, 1)
        self.app.send(1, 2, 0)
        self.assertEqual(self.app.controller.requests.qsize(), 1)

    def test_window_buttons_and_stop_during_motion(self):
        words = [0] * 32
        self.app.connected = True
        self.app.render(State(tuple(words)))
        self.app.update_controls()
        self.assertTrue(all(str(b["state"]) == "disabled" for b in self.app.window_controls))
        words[28:31] = [1, 500, 500]
        self.app.render(State(tuple(words)))
        self.app.update_controls()
        self.assertEqual(str(self.app.window_controls[0]["state"]), "normal")
        self.assertEqual(str(self.app.window_controls[1]["state"]), "disabled")
        self.app.window_controls[0].invoke()
        self.assertEqual(self.app.controller.requests.get_nowait(), ("command", 7, 1, 0))
        self.assertTrue(all(str(b["state"]) == "normal" for b in self.app.stop_controls))
        self.app.stop_controls[1].invoke()
        self.assertEqual(self.app.controller.requests.get_nowait(), ("command", 6, 0, 0))
        self.app.busy = False
        words[26:28] = [1, 300]
        self.app.render(State(tuple(words)))
        self.app.update_controls()
        self.assertTrue(all(str(b["state"]) == "disabled" for b in self.app.window_controls))
        self.assertIn("开窗方向", self.app.detail.get())
        self.assertNotIn("°", self.app.detail.get())
        words[26:31] = [0, 0, 2, 500, 480]
        self.app.render(State(tuple(words)))
        self.app.update_controls()
        self.assertEqual(str(self.app.window_controls[0]["state"]), "disabled")
        self.assertEqual(str(self.app.window_controls[1]["state"]), "normal")
        self.assertEqual(self.app.close_ms.get(), 480)

    def test_calibration_and_reference_do_not_send_motion(self):
        self.app.connected = True
        self.app.open_ms.set(500)
        self.app.close_ms.set(485)
        self.app.calibrate_times()
        self.assertEqual(self.app.controller.requests.get_nowait(), ("command", 8, 500, 485))
        self.app.busy = False
        with patch("app.messagebox.askyesno", return_value=False):
            self.app.confirm_closed()
        self.assertTrue(self.app.controller.requests.empty())
        with patch("app.messagebox.askyesno", return_value=True):
            self.app.confirm_closed()
        self.assertEqual(self.app.controller.requests.get_nowait(), ("command", 9, 1, 0))

    def test_curtain_speed_requires_apply_and_reads_back(self):
        self.app.connected = True
        words = [0] * 32
        words[31] = 50
        self.app.render(State(tuple(words)))
        self.app.update_controls()
        self.assertEqual(str(self.app.curtain_apply["state"]), "disabled")
        self.app.motors.set(True)
        self.app.update_controls()
        self.assertEqual(str(self.app.curtain_apply["state"]), "normal")
        self.app.curtain_speed.set(30)
        self.assertTrue(self.app.controller.requests.empty())
        self.app.curtain_apply.invoke()
        self.assertEqual(self.app.controller.requests.get_nowait(), ("command", 10, 30, 0))
        # Polling an unchanged device value must not overwrite edits in progress.
        self.app.curtain_speed.set(40)
        self.app.render(State(tuple(words)))
        self.assertEqual(self.app.curtain_speed.get(), 40)
        words[31] = 30
        self.app.render(State(tuple(words)))
        self.assertIn("已应用 30%", self.app.curtain_hint.get())
        self.assertIn("速度档位 30%", self.app.detail.get())

    def test_invalid_curtain_speed_does_not_send(self):
        self.app.connected = True
        self.app.curtain_speed.set(9)
        with patch("app.messagebox.showerror") as error:
            self.app.apply_curtain_speed()
        error.assert_called_once()
        self.assertTrue(self.app.controller.requests.empty())


if __name__ == "__main__":
    unittest.main()
