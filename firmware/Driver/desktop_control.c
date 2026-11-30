#include "config.h"
#if DESKTOP_CONTROL_ENABLE
#include "desktop_control.h"
#include "led.h"
#include "fan.h"
#include "servo.h"
#include "stepper.h"
#include "window_motion.h"

#define MAILBOX_MAGIC 0x4149484dUL
#define HOST_TIMEOUT_MS 3000UL

volatile desktop_mailbox_t g_desktop_mailbox;
static uint32_t s_host, s_alive, s_publish;
static uint8_t s_seen_host, s_valid, s_error = 255;
static uint32_t s_temp, s_humi, s_last_ok;

static void stop_motion(uint32_t now)
{
    fan_drive(1, 0);
    stepper_cmd(STEPPER_STOPPED);
    window_motion_stop(now);
}

void desktop_init(void)
{
    window_motion_init();
    g_desktop_mailbox.version = 4;
    g_desktop_mailbox.size = sizeof(desktop_mailbox_t);
    g_desktop_mailbox.dht_error = 255;
    __DMB();
    g_desktop_mailbox.magic = MAILBOX_MAGIC;
}

void desktop_sensor(const dht11_data_t *data, uint8_t error, uint32_t now)
{
    s_error = error;
    if (error == 0) {
        s_valid = 1;
        s_temp = (uint32_t)data->temp_int * 10 + data->temp_dec;
        s_humi = (uint32_t)data->humi_int * 10 + data->humi_dec;
        s_last_ok = now;
    }
}

/* 0=status, 1=LED(room 0..3,on 0/1), 2=fan(dir 0/1,speed 0..100),
 * 3=REMOVED (unbounded angle API is unsafe for the installed 360 servo),
 * 4=curtain(open=0,close=1,stop=2), 5=all LEDs off + stop motion,
 * 6=servo neutral then PWM off, 7=window(close=0/open=1, arg1=0).
 * 8=set independent open/close ms, 9=operator confirms closed(arg0=1,arg1=0).
 * 10=curtain speed(arg0=10..100%,arg1=0), setting alone never starts motion.
 * result: 0=applied,1=unsupported,2=invalid,3=no host,4=busy,5=position forbids.
 */
void desktop_tick(uint32_t now)
{
    uint32_t seq, op, a, b, result;
    uint8_t id, status;
    window_motion_e motion;
    window_position_e position;
    if (g_desktop_mailbox.host_heartbeat != s_host) {
        s_host = g_desktop_mailbox.host_heartbeat;
        s_alive = now;
        s_seen_host = 1;
        g_desktop_mailbox.failsafe = 0;
    }
    if (s_seen_host && (uint32_t)(now - s_alive) >= HOST_TIMEOUT_MS) {
        if (!g_desktop_mailbox.failsafe) stop_motion(now);
        g_desktop_mailbox.failsafe = 1;
    }

    seq = g_desktop_mailbox.cmd_seq;
    if (seq != g_desktop_mailbox.ack_seq) {
        __DMB();
        op = g_desktop_mailbox.opcode;
        a = g_desktop_mailbox.arg0;
        b = g_desktop_mailbox.arg1;
        __DMB();
        if (seq != g_desktop_mailbox.cmd_seq) return;
        result = 0;
        if ((!s_seen_host || g_desktop_mailbox.failsafe) && op != 0 && op != 5 && op != 6)
            result = 3;
        else switch (op) {
        case 0: break;
        case 1:
            if (a >= LED_NUM || b > 1) result = 2;
            else if (b) led_on((uint8_t)a);
            else led_off((uint8_t)a);
            break;
        case 2:
            if (a > 1 || b > 100) result = 2;
            else fan_drive((uint8_t)a, (uint8_t)b);
            break;
        case 3:
            result = 1;
            break;
        case 4:
            if (a > STEPPER_STOPPED) result = 2;
            else stepper_cmd((stepper_state_e)a);
            break;
        case 5:
            stop_motion(now);
            for (id = 0; id < LED_NUM; id++) led_off(id);
            break;
        case 6: window_motion_stop(now); break;
        case 7:
            if (a > 1 || b != 0) result = 2;
            else {
                status = window_motion_start((uint8_t)a, now);
                if (status) result = status == 1 ? 4U : 5U;
            }
            break;
        case 8:
            status = window_configure_times(a, b);
            if (status) result = status == 1 ? 4U : 2U;
            break;
        case 9:
            if (a != 1 || b != 0) result = 2;
            else if (window_confirm_closed()) result = 4;
            break;
        case 10:
            if (b != 0 || stepper_set_speed(a)) result = 2;
            break;
        default: result = 1; break;
        }
        g_desktop_mailbox.result = result;
        __DMB();
        g_desktop_mailbox.ack_seq = seq;
    }

    if ((uint32_t)(now - s_publish) < 20) return;
    s_publish = now;
    g_desktop_mailbox.state_seq++;
    __DMB();
    g_desktop_mailbox.uptime_ms = now;
    g_desktop_mailbox.leds = (uint32_t)(led_state(0) | (led_state(1) << 1)
                            | (led_state(2) << 2) | (led_state(3) << 3));
    g_desktop_mailbox.fan_on = fan_speed_pct() != 0;
    g_desktop_mailbox.fan_dir = fan_state() == FAN_CCW ? 0 : 1;
    g_desktop_mailbox.fan_speed = fan_speed_pct();
    g_desktop_mailbox.servo_angle = servo_angle();
    g_desktop_mailbox.servo_pwm = servo_enabled();
    motion = window_motion_state();
    g_desktop_mailbox.window_motion = (uint32_t)motion;
    g_desktop_mailbox.window_remaining_ms = window_motion_remaining(now);
    position = window_position();
    g_desktop_mailbox.window_position = (uint32_t)position;
    g_desktop_mailbox.window_open_ms = window_open_ms();
    g_desktop_mailbox.window_close_ms = window_close_ms();
    g_desktop_mailbox.curtain_pos = stepper_pos_pct();
    g_desktop_mailbox.curtain_busy = stepper_busy();
    g_desktop_mailbox.curtain_speed = stepper_speed_pct();
    g_desktop_mailbox.dht_valid = s_valid;
    g_desktop_mailbox.temp_x10 = s_temp;
    g_desktop_mailbox.humi_x10 = s_humi;
    g_desktop_mailbox.dht_error = s_error;
    g_desktop_mailbox.dht_last_ok_ms = s_last_ok;
    __DMB();
    g_desktop_mailbox.state_seq++;
}
#endif
