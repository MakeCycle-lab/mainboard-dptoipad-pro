#ifndef __TIMER_H
#define __TIMER_H

#include "debug.h"

// 系统时钟定义 - 必须与system_ch32x035.c中的配置一致
#define SYSTEM_CLOCK        48000000    // 48MHz

// 时基定时器相关定义
#define BASE_TMR                TIM3
#define BASE_TMR_CLK           RCC_APB1Periph_TIM3
#define BASE_TMR_PERIOD        10000   // 10ms period
#define BASE_TMR_PRESCALER     (SYSTEM_CLOCK/1000000)  // 分频至1MHz (1us)
#define TIMER_BASE_MS      10      // 基准时间10ms

/*
 * 定时器参数计算说明：
 * 1. 系统时钟：48MHz
 * 2. 分频系数：48 (48MHz/48 = 1MHz = 1us)
 * 3. 计数周期：10000 (10000us = 10ms)
 * 
 * 注意：如果修改了系统时钟，分频值会自动调整，
 * 保持定时器时基为1us，确保10ms定时精度不变
 */

// 定时器任务状态
typedef struct {
    volatile uint32_t start_time;    // 开始时间（单位：10ms）
    volatile uint32_t delay;         // 延时时间（单位：10ms）
    volatile uint8_t running;        // 是否在运行
} timer_task_t;

// 时基计数器变量声明
extern volatile uint32_t g_timer_ms;    // 全局时基计数器，每10ms增加1

// 函数声明
void timer_base_init(void);
void timer_base_update(void);                              // 定时器基准更新
uint32_t get_timer_value(void);
void timer_task_start(timer_task_t* task, uint32_t delay);
uint8_t timer_task_check(timer_task_t* task);
   
	 
	 
	 
	 
#endif











