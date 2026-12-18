#include "led.h"
#include <string.h>
// 外部变量声明
extern uint8_t led_is_on;
extern uint8_t power_state;

// 电源状态定义
#define POWER_STATE_OFF 0
#define POWER_STATE_ON 1

// 全局LED闪烁控制结构体
led_flash_ctrl_t led_flash_ctrl = {0};

// LED闪烁定时器
timer_task_t led_flash_timer = {0};

// 阻塞式LED闪烁函数
void LED_FLASH_QUICK(uint8_t times)
{
    while(times--)
    {
        LED_ON();
        Delay_Ms(50);   // 亮50ms
        LED_OFF();
        Delay_Ms(50);   // 灭50ms
    }
    
    // 恢复LED状态
    if (power_state == POWER_STATE_ON)
    {
        if (led_is_on)
        {
            LED_ON();
        }
        else
        {
            LED_OFF();
        }
    }
}

// 初始化LED状态
void led_state_init(void)
{
    // 硬件初始化
    led_gpio_init();

    // 初始化LED闪烁控制结构体
    memset(&led_flash_ctrl, 0, sizeof(led_flash_ctrl));
    
    // 初始化LED闪烁定时器
    memset(&led_flash_timer, 0, sizeof(led_flash_timer));
}

// 硬件初始化
void led_gpio_init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    RCC_APB2PeriphClockCmd(LED_GPIO_CLK, ENABLE);
    
    GPIO_InitStructure.GPIO_Pin = LED_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED_GPIO, &GPIO_InitStructure);
    
    // 默认关闭LED (高电平熄灭)
    LED_OFF();
}


// 非阻塞LED闪烁启动函数
void led_flash_start(uint16_t on_time, uint16_t off_time, uint16_t interval_time, uint8_t repeat_count)
{
    // 保存当前LED状态，用于闪烁结束后恢复
    led_flash_ctrl.original_led_state = led_is_on;
    
    // 设置闪烁参数
    led_flash_ctrl.on_time = on_time;
    led_flash_ctrl.off_time = off_time;
    led_flash_ctrl.interval_time = interval_time;
    led_flash_ctrl.repeat_count = repeat_count;
    led_flash_ctrl.current_count = 0;
    led_flash_ctrl.state = 1; // 从亮状态开始
    led_flash_ctrl.is_active = 1;
    
    // 立即开始第一个亮状态
    LED_ON();
    
    // 启动定时器，时间为亮的持续时间
    timer_task_start(&led_flash_timer, on_time / TIMER_BASE_MS);
}

// 停止LED闪烁
void led_flash_stop(void)
{
    // 如果没有闪烁任务，直接返回
    if (!led_flash_ctrl.is_active)
    {
        return;
    }
    
    // 停止定时器
    led_flash_timer.running = 0;
    
    // 重置闪烁控制结构体
    led_flash_ctrl.is_active = 0;
    led_flash_ctrl.state = 0;
    
    // 恢复LED状态
    if (power_state == POWER_STATE_ON)
    {
        if (led_is_on)
        {
            LED_ON();
        }
        else
        {
            LED_OFF();
        }
    }
    else if (power_state == POWER_STATE_OFF && led_is_on)
    {
        // 在睡眠状态下，如果LED功能开启，则重新启动睡眠闪烁
        led_flash_start(LED_BLINK_INTERVAL * TIMER_BASE_MS, LED_BLINK_INTERVAL * TIMER_BASE_MS, 0, 0);
    }
    else
    {
        // 睡眠状态下，LED功能关闭，确保LED熄灭
        LED_OFF();
    }
}

// LED闪烁处理函数，需要在主循环中周期性调用
void led_flash_process(void)
{
    // 如果闪烁未激活，直接返回
    if (!led_flash_ctrl.is_active)
    {
        return;
    }
    
    // 检查定时器是否到期
    if (timer_task_check(&led_flash_timer))
    {
        // 根据当前状态切换到下一个状态
        switch (led_flash_ctrl.state)
        {
        case 1: // 当前是亮状态，切换到灭状态
            LED_OFF();
            led_flash_ctrl.state = 2;
            timer_task_start(&led_flash_timer, led_flash_ctrl.off_time / TIMER_BASE_MS);
            break;
            
        case 2: // 当前是灭状态
            // 检查是否需要间隔
            if (led_flash_ctrl.interval_time > 0)
            {
                led_flash_ctrl.state = 3; // 进入间隔状态
                timer_task_start(&led_flash_timer, led_flash_ctrl.interval_time / TIMER_BASE_MS);
            }
            else
            {
                // 没有间隔，增加计数并检查是否完成所有重复
                led_flash_ctrl.current_count++;
                
                if (led_flash_ctrl.repeat_count == 0 || led_flash_ctrl.current_count < led_flash_ctrl.repeat_count)
                {
                    // 继续下一次闪烁
                    LED_ON();
                    led_flash_ctrl.state = 1;
                    timer_task_start(&led_flash_timer, led_flash_ctrl.on_time / TIMER_BASE_MS);
                }
                else
                {
                    // 完成所有重复，停止闪烁
                    led_flash_stop();
                }
            }
            break;
            
        case 3: // 当前是间隔状态
            // 增加计数并检查是否完成所有重复
            led_flash_ctrl.current_count++;
            
            if (led_flash_ctrl.repeat_count == 0 || led_flash_ctrl.current_count < led_flash_ctrl.repeat_count)
            {
                // 继续下一次闪烁
                LED_ON();
                led_flash_ctrl.state = 1;
                timer_task_start(&led_flash_timer, led_flash_ctrl.on_time / TIMER_BASE_MS);
            }
            else
            {
                // 完成所有重复，停止闪烁
                led_flash_stop();
            }
            break;
            
        default:
            // 未知状态，重置
            led_flash_stop();
            break;
        }
    }
}

// 设置LED常亮状态
void led_set_steady(void)
{
    // 检查是否有突发闪烁任务
    if (led_flash_ctrl.is_active && led_flash_ctrl.repeat_count > 0)
    {
        // 有突发闪烁任务，不干扰它
        return;
    }
    
    // 停止无限循环闪烁任务
    if (led_flash_ctrl.is_active && led_flash_ctrl.repeat_count == 0)
    {
        led_flash_timer.running = 0;
        led_flash_ctrl.is_active = 0;
    }
    
    // 根据led_is_on设置LED状态
    if (led_is_on)
    {
        LED_ON();
    }
    else
    {
        LED_OFF();
    }
}

// 设置LED睡眠闪烁状态
void led_set_sleep_blink(void)
{
    // 检查是否有突发闪烁任务
    if (led_flash_ctrl.is_active && led_flash_ctrl.repeat_count > 0)
    {
        // 有突发闪烁任务，不干扰它
        return;
    }
    
    // 如果LED功能开启且当前没有无限循环闪烁任务
    if (led_is_on && (!led_flash_ctrl.is_active || led_flash_ctrl.repeat_count != 0))
    {
        // 停止当前任务
        if (led_flash_ctrl.is_active)
        {
            led_flash_timer.running = 0;
            led_flash_ctrl.is_active = 0;
        }
        
        // 启动无限循环的LED闪烁，亮灭时间为LED_BLINK_INTERVAL，无间隔
        led_flash_start(LED_BLINK_INTERVAL * TIMER_BASE_MS, LED_BLINK_INTERVAL * TIMER_BASE_MS, 0, 0);
    }
    else if (!led_is_on)
    {
        // LED功能关闭时确保LED熄灭
        if (led_flash_ctrl.is_active && led_flash_ctrl.repeat_count == 0)
        {
            led_flash_timer.running = 0;
            led_flash_ctrl.is_active = 0;
        }
        LED_OFF();
    }
}

// 兼容原有LED_FLASH_QUICK的非阻塞版本
void LED_FLASH_QUICK_NON_BLOCKING(uint8_t times)
{
    // 保存当前任务状态
    uint8_t was_sleep_blinking = (led_flash_ctrl.is_active && led_flash_ctrl.repeat_count == 0);
    
    // 停止当前可能正在进行的闪烁
    led_flash_timer.running = 0;
    led_flash_ctrl.is_active = 0;
    
    // 使用50ms的亮灭时间，无间隔，闪烁指定次数
    led_flash_start(150, 150, 0, times);
    
    // 记录是否是从睡眠闪烁状态切换过来的
    if (was_sleep_blinking && power_state == POWER_STATE_OFF)
    {
        led_flash_ctrl.original_led_state = 1; // 确保闪烁结束后恢复睡眠闪烁
    }
}