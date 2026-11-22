#include "led.h"

/* ============================================================
 * LED 驱动实现待定 —— 宏已就位(见 led.h),方案想好后在此编写
 *
 * 思考提示(可选项,不强制):
 *   - 直接寄存器:BSRR(置位)/ BRR(复位)/ ODR ^=(翻转),原子无撕裂
 *   - 标准库:GPIO_WriteBit / GPIO_Write / GPIO_ReadOutputDataBit
 *   - PB3(JTDO)/ PB4(NJTRST) 用前需 GPIO_PinRemapConfig 关 JTAG 留 SWD
 * ============================================================ */

/* 占位声明:避免空翻译单元,实现时删除 */
typedef int led_impl_reserved_t;
