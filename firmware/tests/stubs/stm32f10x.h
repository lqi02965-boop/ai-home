/* Host-only shim for testing the pure window state machine. Not in Keil paths. */
#ifndef HOST_STM32F10X_H
#define HOST_STM32F10X_H
#include <stdint.h>
extern uint32_t host_primask;
static inline uint32_t __get_PRIMASK(void) { return host_primask; }
static inline void __disable_irq(void) { host_primask = 1; }
static inline void __set_PRIMASK(uint32_t value) { host_primask = value; }
/* Minimal GPIO declarations for compiling the real stepper driver on host. */
typedef struct { volatile uint32_t BSRR; } GPIO_TypeDef;
typedef struct { uint16_t GPIO_Pin; uint32_t GPIO_Mode, GPIO_Speed; } GPIO_InitTypeDef;
extern GPIO_TypeDef host_gpio_b;
#define GPIOB (&host_gpio_b)
#define GPIO_Pin_12 (1U << 12)
#define GPIO_Pin_13 (1U << 13)
#define GPIO_Pin_14 (1U << 14)
#define GPIO_Pin_15 (1U << 15)
#define GPIO_Mode_Out_PP 1U
#define GPIO_Speed_2MHz  2U
#define RCC_APB2Periph_GPIOB 1U
#define ENABLE 1U
void RCC_APB2PeriphClockCmd(uint32_t peripheral, uint32_t state);
void GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *gpio);
#endif
