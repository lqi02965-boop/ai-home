#include "stm32f10x.h"
#include "led.h"
#include "fan.h"
#include "servo.h"
#include "stepper.h"
#include "delay.h"
#include "uart.h"
#include "dht11.h"
#include "esp8266.h"
#include "config.h"
#if DESKTOP_CONTROL_ENABLE
#include "desktop_control.h"
#include "window_motion.h"
#endif
#if NET_ENABLE
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#endif

/* ============================================================
 * AI小智全屋智能 · SWD 桌面 / 云端 / 可选驱动演示
 * 驱动:led / delay(DWT) / uart / fan(PWM) / servo(开窗) / stepper(窗帘) / dht11 / esp8266+mqtt(网络)
 *
 * 当前默认 DESKTOP_CONTROL_ENABLE=1:ST-Link SWD 本地桌面控制，无需 ESP/WiFi。
 * DRIVER_DEMO_ENABLE=1 且桌面模式关闭时，才执行以下驱动演示:
 *   [test1] 四灯同亮 1s → 同灭 1s
 *   [test2] 风扇正转 50% → 100% → 反转 50% → 停
 *   舵机上电关闭 PWM,不自动演示;仅由 window 命令驱动
 *   [test6] 窗帘步进 开帘到100% → 到位自动回关(非阻塞引擎,验证正反序)
 *   [test4] 四灯轮流翻转(500ms)+ [test5] 每 2s 读 DHT11
 *
 * NET_ENABLE=1 且桌面模式关闭(填好 secret_config.h 后):
 *   阻塞组网(WiFi→TCP→MQTT 登录→订阅)→ 下行命令应用
 *   + 5s 周期上报 state 帧(真实温湿度)+ 30s 心跳 + 失败整链重建
 * 串口:USART2 PA2/PA3,115200-8-N-1;网络:USART1 PA9/PA10
 * ============================================================ */

/* 非 static:esp8266.c 判下行"空闲间隔"要用这个毫秒计数(两模式都需要) */
extern volatile uint32_t g_sys_ms;
volatile uint32_t g_sys_ms = 0;

void SysTick_Handler(void);
void SysTick_Handler(void)
{
    g_sys_ms++;
#if DESKTOP_CONTROL_ENABLE
    window_motion_tick(g_sys_ms);
    stepper_tick();
#endif
}

#if NET_ENABLE
/* ---------------- 云命令应用(PROTOCOL v1,载荷为紧凑 JSON) ---------------- */
static volatile uint8_t g_force_report = 0;

/* 轻量 JSON 取值:允许冒号两侧有空白,不引入动态内存或完整 JSON 库。
 * IoTDA 下行格式:
 * {"service_id":"AIHome","command_name":"led","paras":{"room":"living","v":1}}
 * 同时保留旧版 {"t":"led",...} 的兼容解析。 */
static const char *json_value(const char *json, const char *key)
{
    const char *p = json;
    size_t key_len = strlen(key);

    while ((p = strchr(p, '"')) != NULL)
    {
        p++;
        if (strncmp(p, key, key_len) == 0 && p[key_len] == '"')
        {
            p += key_len + 1;
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
            if (*p != ':') continue;
            p++;
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
            return p;
        }
    }
    return NULL;
}

static const char *json_string_value(const char *json, const char *key)
{
    const char *v = json_value(json, key);
    return (v != NULL && *v == '"') ? v + 1 : NULL;
}

static uint8_t json_string_is(const char *json, const char *key, const char *expected)
{
    const char *v = json_string_value(json, key);
    size_t n = strlen(expected);
    return (v != NULL && strncmp(v, expected, n) == 0 && v[n] == '"') ? 1 : 0;
}

static uint8_t json_int_value(const char *json, const char *key, int *out)
{
    const char *v = json_value(json, key);
    if (v == NULL) return 0;
    *out = atoi(v);
    return 1;
}

static uint8_t command_is(const char *json, const char *name)
{
    return json_string_is(json, "command_name", name)
        || json_string_is(json, "t", name);
}

static void apply_command(const char *p)
{
    if (command_is(p, "led"))
    {
        const char *r = json_string_value(p, "room");
        int val;
        uint8_t id = LED_NUM;

        if (r != NULL)
        {
            if      (strncmp(r, "living",  6) == 0) id = LED_LIVING;
            else if (strncmp(r, "kitchen", 7) == 0) id = LED_KITCHEN;
            else if (strncmp(r, "bath",    4) == 0) id = LED_BATH;
            else if (strncmp(r, "bed",     3) == 0) id = LED_BED;
        }
        if (id < LED_NUM && json_int_value(p, "v", &val))
        {
            if (val) led_on((uint8_t)id);
            else     led_off((uint8_t)id);
            uart2_println("[cmd] led applied");
        }
    }
    else if (command_is(p, "fan"))
    {
        int val;
        if (json_int_value(p, "v", &val))
        {
            uint8_t spd = fan_speed_pct();
            fan_set(val ? FAN_CW : FAN_OFF);
            if (val && spd > 0) {
                fan_speed(spd);     /* 开 = 保持原转速(原速 0 时 fan_set 已给全速兜底) */
            } else if (!val) {
                fan_speed(0);       /* 关 = v 0 即停,on/speed 上报同步归零 */
            }
            uart2_println("[cmd] fan applied");
        }
    }
    else if (command_is(p, "fan_dir"))
    {
        int val;
        if (json_int_value(p, "v", &val))
        {
            uint8_t spd = fan_speed_pct();
            fan_set(val ? FAN_CW : FAN_CCW);
            if (spd > 0) {
                fan_speed(spd);     /* 换向保持转速 */
            }
            uart2_println("[cmd] fan_dir applied");
        }
    }
    else if (command_is(p, "fan_speed"))
    {
        int val;
        if (json_int_value(p, "v", &val))
        {
            if (val < 0)   val = 0;
            if (val > 100) val = 100;
            fan_speed((uint8_t)val);    /* v=0 即停(on 同步 0);v>0 自动开机 */
            uart2_println("[cmd] fan_speed applied");
        }
    }
    else if (command_is(p, "window"))
    {
        if (json_string_is(p, "v", "open"))
        {
            servo_set_angle(WINDOW_ANGLE_OPEN);
            uart2_println("[cmd] window open applied");
        }
        else if (json_string_is(p, "v", "close"))
        {
            servo_set_angle(WINDOW_ANGLE_CLOSED);
            uart2_println("[cmd] window close applied");
        }
    }
    else if (command_is(p, "curtain"))
    {
        if (json_string_is(p, "v", "open"))
        {
            stepper_cmd(STEPPER_OPEN);
            uart2_println("[cmd] curtain open applied");
        }
        else if (json_string_is(p, "v", "close"))
        {
            stepper_cmd(STEPPER_CLOSE);
            uart2_println("[cmd] curtain close applied");
        }
        else if (json_string_is(p, "v", "stop"))
        {
            stepper_cmd(STEPPER_STOPPED);
            uart2_println("[cmd] curtain stop applied");
        }
    }
    else if (command_is(p, "report"))
    {
        g_force_report = 1;
    }
}

/* ---------------- 上报 state 帧(PROTOCOL v1) ----------------
 * temp/humi 用最近一次 DHT11 读数(未读到时为 0)
 * window 由舵机角度换算:两端点 → open/closed,中间角 → moving(动作中);
 * curtain 由步进行程换算:行进中 → moving,两端点 → open/closed,中途暂停 → stopped;
 * led/fan 用真实状态 */
static uint8_t publish_state(const dht11_data_t *d)
{
    char json[320];
    int json_len;
    uint8_t ang = servo_angle(), wpos = 0, cpos = stepper_pos_pct();
    const char *wstate = "moving", *cstate = "stopped";

    if (ang <= WINDOW_ANGLE_CLOSED) {
        wstate = "closed";
    } else if (ang >= WINDOW_ANGLE_OPEN) {
        wstate = "open";
    }
    if (WINDOW_ANGLE_OPEN > WINDOW_ANGLE_CLOSED) {
        wpos = (uint8_t)((uint32_t)(ang - WINDOW_ANGLE_CLOSED) * 100
                         / (WINDOW_ANGLE_OPEN - WINDOW_ANGLE_CLOSED));
    }
    if (stepper_busy()) {
        cstate = "moving";
    } else if (cpos >= 100) {
        cstate = "open";
    } else if (cpos == 0) {
        cstate = "closed";
    }

    json_len = snprintf(json, sizeof(json),
             "{\"services\":[{\"service_id\":\"%s\",\"properties\":{"
             "\"temp\":%u.%u,\"humi\":%u.%u,"
             "\"led_living\":%u,\"led_kitchen\":%u,\"led_bath\":%u,\"led_bed\":%u,"
             "\"window_state\":\"%s\",\"window_pos\":%u,"
             "\"curtain_state\":\"%s\",\"curtain_pos\":%u,"
             "\"fan_on\":%u,\"fan_dir\":%u,\"fan_speed\":%u}}]}",
             IOTDA_SERVICE_ID,
             d->temp_int, d->temp_dec, d->humi_int, d->humi_dec,
             led_state(LED_LIVING), led_state(LED_KITCHEN),
             led_state(LED_BATH), led_state(LED_BED),
             wstate, wpos, cstate, cpos,
             (fan_state() == FAN_CW || fan_state() == FAN_CCW) ? 1 : 0,
             (fan_state() == FAN_CCW) ? 0 : 1,
             fan_speed_pct());
    if (json_len < 0 || json_len >= (int)sizeof(json)) {
        uart2_println("[net] state json overflow");
        return 1;
    }
    return Net_Publish(json);
}
#endif /* NET_ENABLE */

/* uint8 → 十进制字符串(≤3 位,buf 至少 4 字节) */
static void u8_to_str(uint8_t v, char *buf)
{
    char tmp[4];
    uint8_t n = 0, i;

    do {
        tmp[n++] = '0' + v % 10;
        v /= 10;
    } while (v);
    for (i = 0; i < n; i++) {
        buf[i] = tmp[n - 1 - i];
    }
    buf[n] = '\0';
}

/* 一行温湿度日志:temp=xx.xC humi=xx.x%RH */
static void dht11_report(const dht11_data_t *d)
{
    char b[4];

    uart2_send("[test4] temp=");
    u8_to_str(d->temp_int, b);
    uart2_send(b);
    uart2_send(".");
    u8_to_str(d->temp_dec, b);
    uart2_send(b);
    uart2_send("C humi=");
    u8_to_str(d->humi_int, b);
    uart2_send(b);
    uart2_send(".");
    u8_to_str(d->humi_dec, b);
    uart2_send(b);
    uart2_println("%RH");
}

int main(void)
{
    uint8_t err, curtain_busy_prev = 0;
    dht11_data_t d = {0};
    uint32_t now, last_dht_ms = 0;
#if DRIVER_DEMO_ENABLE
    uint8_t i = 0;
    uint32_t last_led_ms = 0;
#endif
#if NET_ENABLE
    uint32_t last_report_ms = 0, last_heart_ms = 0;
    uint8_t  net_fail_cnt = 0;
#endif
#if DRIVER_DEMO_ENABLE
    static const uint16_t s_seq[4]   = { Living, Kitchen, Bathroom, Bedroom };
    static const char *s_names[4]    = { "Living", "Kitchen", "Bathroom", "Bedroom" };
#endif

    delay_init();       /* 内核 DWT 周期计数延时(v0.7),1µs/tick */
    leds_init();        /* 四路灯:推挽输出,默认高电平(低电平亮 ⇒ 全灭) */
    fan_init();         /* 风扇:PA0 = TIM2_CH1 PWM(AIA),PA1 = 方向线(AIB),默认待机 */
    servo_init();       /* 舵机:默认关闭 PWM,PA6 拉低,收到 window 命令才动作 */
    stepper_init();     /* 窗帘:PB12~15 = ULN2003 IN1~IN4,断相,位置=0(关死) */
    dht11_init();       /* 温湿度:PB10 开漏输出,外部 4.7kΩ 上拉,释放总线 */
    uart2_init();
    uart2_println("AIHome stm32_driver boot | drivers ready | USART2@115200");

    SysTick_Config(SystemCoreClock / 1000);   /* 1ms 节拍:g_sys_ms(网络空闲判据用) */
#if DESKTOP_CONTROL_ENABLE
    desktop_init();
    uart2_println("[desktop] SWD mailbox ready; cloud/demo disabled");
#endif

#if NET_ENABLE
    /* 组网: WiFi → TCP → MQTT 登录 → 订阅(内部自动重试,阻塞;
     * 占位凭据下会一直打印 "waiting esp8266...",属预期) */
    uart2_println("[net] NET_ENABLE=1, starting WiFi/TCP/MQTT...");
    Net_Init(WIFI_SSID, WIFI_PASS);
    uart2_println("[net] ready (subscribed IoTDA commands)");
#endif

#if DRIVER_DEMO_ENABLE
    /* 测试 1:整组翻转 LED_ALL —— 上电四灯同时亮 1s 再同时灭 1s */
    led_change(LED_ALL);
    uart2_println("[test1] LED_ALL toggled -> all ON");
    delay_ms(1000);
    led_change(LED_ALL);
    uart2_println("[test1] LED_ALL toggled -> all OFF");
    delay_ms(1000);

    /* 测试 2:风扇 PWM 调速 正转 50% 2s → 正转 100% 2s → 反转 50% 2s → 停 */
    uart2_println("[test2] fan CW 50% 2s");
    fan_set(FAN_CW);
    fan_speed(50);
    delay_ms(2000);
    uart2_println("[test2] fan CW 100% 2s");
    fan_speed(100);
    delay_ms(2000);
    uart2_println("[test2] fan CCW 50% 2s");
    fan_set(FAN_CCW);
    fan_speed(50);
    delay_ms(2000);
    fan_set(FAN_OFF);
    uart2_println("[test2] fan stop");
#endif

    /* 不执行舵机上电演示:保持 PWM 关闭,等待明确的 window 命令。 */

#if DRIVER_DEMO_ENABLE && !NET_ENABLE
    /* 测试 6:窗帘步进演示(仅本地模式):上电开帘到 100%,到位自动回关,
     * 验证正反序时序与断相保持;NET 模式下复位不自动动作窗帘 */
    stepper_cmd(STEPPER_OPEN);
    uart2_println("[test6] curtain opening -> 100% ...");
#endif

    /* 主循环:测试 4(轮流翻转)+ 测试 5(DHT11)+ 窗帘步进引擎 + 网络业务(NET_ENABLE=1) */
    while (1) {
        now = g_sys_ms;
#if DESKTOP_CONTROL_ENABLE
        desktop_tick(now);
#endif

        /* 窗帘步进引擎(两模式共用):到拍走拍,到位自动断相 */
#if !DESKTOP_CONTROL_ENABLE
        stepper_tick();
#endif
        if (curtain_busy_prev && !stepper_busy())
        {
#if DRIVER_DEMO_ENABLE && !NET_ENABLE
            if (stepper_pos_pct() >= 100) {
                stepper_cmd(STEPPER_CLOSE);
                uart2_println("[test6] opened 100%, auto closing -> 0%");
            } else {
                uart2_println("[test6] closed 0%, curtain demo done");
            }
#else
            uart2_println("[curtain] stopped");
#endif
        }
        curtain_busy_prev = stepper_busy();

#if DRIVER_DEMO_ENABLE
        /* 测试 4:单灯轮流翻转,每 500ms 轮到下一盏 */
        if (now - last_led_ms >= 500) {
            last_led_ms = now;
            led_change(s_seq[i]);
            uart2_send("[test4] toggle: ");
            uart2_send(s_names[i]);
            uart2_println("");
            i = (i + 1) % 4;
        }
#endif

        /* 测试 5:每 2s 读一次温湿度(手册要求两次读取间隔 ≥1s) */
        if (now - last_dht_ms >= 2000) {
            last_dht_ms = now;
            err = dht11_read(&d);
#if DESKTOP_CONTROL_ENABLE
            desktop_sensor(&d, err, g_sys_ms);
#endif
            if (err == 0) {
                dht11_report(&d);
            } else if (err == 1) {
                uart2_println("[test5] dht11 no response (check wiring / 4.7k pull-up)");
            } else {
                uart2_println("[test5] dht11 checksum error");
            }
        }

#if NET_ENABLE
        /* 网络业务:下行命令 / 心跳 / 周期上报 / 断链重建 */
        {
            const char *payload, *request_id;
            uint16_t plen;
            if (Net_GetDownlink(&payload, &plen, &request_id))
            {
                uart2_println("[cmd] downlink received");
                apply_command(payload);
                net_fail_cnt += Net_CommandReply(request_id, 0);
            }
            if (now - last_heart_ms >= HEARTBEAT_PERIOD_MS)
            {
                last_heart_ms = now;
                net_fail_cnt += Net_Heartbeat();
                Net_PrintStats();
            }
            if (now - last_report_ms >= REPORT_PERIOD_MS || g_force_report)
            {
                last_report_ms = now;
                g_force_report = 0;
                net_fail_cnt += publish_state(&d);
            }
            if (net_fail_cnt >= LINK_FAIL_RECONNECT)
            {
                net_fail_cnt = 0;
                uart2_println("[net] link dead, full reconnect...");
                Net_Init(WIFI_SSID, WIFI_PASS);
                last_heart_ms = g_sys_ms;
                last_report_ms = g_sys_ms;
            }
        }
#endif
    }
}
