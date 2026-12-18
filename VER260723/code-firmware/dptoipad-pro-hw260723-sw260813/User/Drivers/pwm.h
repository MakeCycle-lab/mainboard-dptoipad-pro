#ifndef __PWM_H
#define __PWM_H

#include "debug.h"
#include "ch32x035_gpio.h" // 确保包含GPIO定义以使用重映射宏

// PWM定时器定义
#define PWM_TIM              TIM2
#define PWM_TIM_CLK         RCC_APB1Periph_TIM2

// 系统时钟定义 - 必须与system_ch32x035.c中的配置一致 (CH32X035默认为48MHz)
#define SYSTEM_CLOCK        48000000    // 48MHz

// PWM频率配置（可修改此值来调整PWM频率）
#define TARGET_PWM_FREQ     94100       // 目标PWM频率(Hz)

// PWM参数自动计算（不需要手动修改）
#define PWM_PERIOD          255         // 固定8位PWM分辨率
#define PWM_PRESCALER       ((SYSTEM_CLOCK / PWM_PERIOD / TARGET_PWM_FREQ) - 1)

/*
 * PWM频率计算：
 * 系统时钟：48MHz (必须与system_ch32x035.c中的配置一致)
 * 当前配置：TARGET_PWM_FREQ = 94.1KHz
 * 
 * LCD背光PWM频率参考范围：
 * 1. <200Hz：可能出现可见闪烁
 * 2. 1KHz-20KHz：可能产生可听噪声
 * 3. 20KHz-200KHz：工业应用推荐范围
 * 4. >200KHz：开关损耗显著增加
 * 
 * 使用说明：
 * 1. 仅需修改TARGET_PWM_FREQ即可改变PWM频率
 * 2. PWM_PERIOD固定为255以保持8位分辨率
 * 3. PWM_PRESCALER会根据目标频率自动计算/*
 * 4. 如果修改了系统时钟，需要同步修改这里的SYSTEM_CLOCK定义
 */

#define PWM_GPIO GPIOC // 亮度PWM控制
#define PWM_GPIO_CLK RCC_APB2Periph_GPIOC
#define PWM_PIN GPIO_Pin_0
// PWM重映射定义 (PC0为TIM2_CH4复用功能5)
#define PWM_REMAP           GPIO_PartialRemap5_TIM2

// 亮度等级数量定义
#define BRIGHTNESS_MIN         10   // 最低亮度，低于2将没有pwm无背光
#define BRIGHTNESS_MAX         255 // 最高亮度

// 亮度调节方向
typedef enum {
    BRIGHTNESS_DIR_UP = 0,
    BRIGHTNESS_DIR_DOWN = 1
} brightness_dir_t;

// 亮度控制结构体
typedef struct {
    uint8_t current_brightness;     // 当前亮度值
    uint8_t second_history_value;   // 第二历史值，用于判断是否有新按键
    uint8_t direction;              // 调节方向
    uint8_t last_saved_brightness;  // 上次保存的亮度值
} brightness_ctrl_t;

extern brightness_ctrl_t brightness_ctrl;

// 函数声明
void pwm_init(void);
void set_pwm_duty(uint8_t duty);
void pwm_output_enable(void);
void pwm_output_disable(void);

#endif
