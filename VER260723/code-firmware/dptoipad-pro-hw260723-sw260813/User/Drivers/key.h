#ifndef __KEY_H
#define __KEY_H

#include "debug.h"
#include "pwm.h"
#include "led.h"

// 按键状态定义
#define KEY_UP   1
#define KEY_DOWN 0

// 按键相关宏定义
#define BRIGHT_KEY_GPIO      GPIOB
#define BRIGHT_KEY_PIN       GPIO_Pin_0      // 亮度调节按键 PB0
#define BRIGHT_KEY_GPIO_CLK  RCC_APB2Periph_GPIOB



// 按键时间参数（基于20ms扫描周期）
#define KEY_FILTER_TIME      3     // 降低消抖时间
#define KEY_LONG_TIME       50     // 减短长按判定时间
#define KEY_LONG_START_TIME  30    // 减短长按开始时间
#define KEY_HOLD_INTERVAL    1     // 减小到1个周期，使调整更快速

// 按键结构定义
typedef struct
{
    uint8_t  state;       // 当前状态
    uint8_t  last_state;  // 上次状态
    uint16_t count;       // 计数值
    uint8_t  long_flag;   // 长按标志
    uint8_t  click_flag;  // 点击标志
    uint8_t  release_flag;// 释放标志
    uint8_t  long_start_flag; // 长按开始标志（新增）
    uint8_t  long_hold_flag;  // 长按保持标志（新增）
    GPIO_TypeDef* gpio;   // GPIO端口
    uint32_t pin;         // GPIO引脚
} key_state_t;

void scan_key(key_state_t *key);
void clear_key_flags(key_state_t *key); // 新增函数声明
void init_key(key_state_t *key, GPIO_TypeDef *gpio, uint32_t pin); // 新增函数声明
void key_gpio_init(void); // 硬件初始化

#endif /* __KEY_H__ */ 
