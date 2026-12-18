#ifndef __LED_H
#define __LED_H

#include "debug.h"
#include "timer.h"

// LED Control LED控制 - PA8  : 低电平点亮，高电平熄灭
#define LED_GPIO                GPIOB
#define LED_PIN                 GPIO_Pin_8
#define LED_GPIO_CLK            RCC_APB2Periph_GPIOB

#define LED_ON()               GPIO_ResetBits(LED_GPIO, LED_PIN)
#define LED_OFF()              GPIO_SetBits(LED_GPIO, LED_PIN)
//#define LED_TOGGLE()           GPIO_ToggleBits(LED_GPIO, LED_PIN)

// LED闪烁间隔时间（单位：定时器基本单位）
#define LED_BLINK_INTERVAL     120  // 120ms

// LED闪烁控制结构体
typedef struct {
    uint16_t on_time;       // LED亮的时间，单位ms
    uint16_t off_time;      // LED灭的时间，单位ms
    uint16_t interval_time; // 亮灭之间的间隔时间，单位ms
    uint8_t repeat_count;   // 重复次数，0表示无限循环
    uint8_t current_count;  // 当前已完成的次数
    uint8_t state;          // 当前状态：0-空闲，1-亮，2-灭，3-间隔
    uint8_t is_active;      // 是否激活
    uint8_t original_led_state; // LED原始状态，用于闪烁结束后恢复
} led_flash_ctrl_t;

extern led_flash_ctrl_t led_flash_ctrl;

// LED闪烁函数声明
void LED_FLASH_QUICK(uint8_t times);

// 硬件初始化
void led_gpio_init(void);

// 状态初始化
void led_state_init(void);

// 非阻塞LED闪烁函数
void led_flash_start(uint16_t on_time, uint16_t off_time, uint16_t interval_time, uint8_t repeat_count);
void led_flash_stop(void);
void led_flash_process(void);

// LED状态控制函数
void led_set_steady(void);
void led_set_sleep_blink(void);

// 兼容原有LED_FLASH_QUICK的非阻塞版本
void LED_FLASH_QUICK_NON_BLOCKING(uint8_t times);

#endif
