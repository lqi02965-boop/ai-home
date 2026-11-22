#include "stm32f10x.h"
#include "led.h"
#include "delay.h"
#include "uart.h"
#include "fan.h"

/* ============================================================
 * AI小智全屋智能 · 驱动测试程序
 * 驱动:led.c(四路灯)/ delay.c(TIM2)/ uart.c(调试串口)/ fan.c(L9110S 风扇)
 * 现象:
 *   [test1] 四灯同亮 1s → 同灭 1s
 *   [test2] 风扇正转 2s → 反转 2s → 停
 *   [test3] 四灯轮流翻转(每 500ms 一盏,串口打印)
 * 串口:USART2 PA2/PA3,115200-8-N-1
 * ============================================================ */

int main(void)
{
    uint8_t i = 0;
    static const uint16_t s_seq[4]   = { Living, Kitchen, Bathroom, Bedroom };
    static const char *s_names[4]    = { "Living", "Kitchen", "Bathroom", "Bedroom" };

    delay_init();       /* TIM2 定时器延时,1µs/tick */
    leds_init();        /* 四路灯:推挽输出,默认高电平(全灭) */
    fan_init();         /* 风扇:PA4/PA5 推挽输出,默认待机 */
    uart2_init();
    uart2_println("AIHome stm32_driver boot | led+fan test | USART2@115200");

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

    /* 测试 3:单灯轮流翻转,每 500ms 轮到下一盏 */
    while (1) {
        led_change(s_seq[i]);
        uart2_send("[test3] toggle: ");
        uart2_send(s_names[i]);
        uart2_println("");
        delay_ms(500);
        i = (i + 1) % 4;
    }
}
