#include "timer.h"
#include "board.h"

volatile uint32_t g_timer_ms = 0;

void timer_base_init(void)
{
    TIM_TimeBaseInitTypeDef  TIM_TimeBaseStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    // 使能时钟
    RCC_APB1PeriphClockCmd(BASE_TMR_CLK, ENABLE);
    
    // 配置定时器基本参数
    // APB1时钟为48MHz
    // 48MHz / 48 = 1MHz (预分频)
    // 1MHz / 10000 = 100Hz (重载值)
    // 定时器中断周期 = 10ms
    TIM_TimeBaseStructure.TIM_Period = BASE_TMR_PERIOD - 1;     // 10000-1
    TIM_TimeBaseStructure.TIM_Prescaler = BASE_TMR_PRESCALER - 1;    // 使用宏计算的分频值
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(BASE_TMR, &TIM_TimeBaseStructure);
    
    // 清除更新中断标志
    TIM_ClearFlag(BASE_TMR, TIM_FLAG_Update);
    
    // 使能更新中断
    TIM_ITConfig(BASE_TMR, TIM_IT_Update, ENABLE);
    
    // 配置NVIC
    NVIC_InitStructure.NVIC_IRQChannel = TIM3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;  // 与官方保持一致
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
    
    // 启动定时器前确保计数器清零
    TIM_SetCounter(BASE_TMR, 0);
    g_timer_ms = 0;
    
    // 启动定时器
    TIM_Cmd(BASE_TMR, ENABLE);
}

uint32_t get_timer_value(void)
{
    return g_timer_ms;
}

void timer_task_start(timer_task_t* task, uint32_t delay)
{
    task->start_time = g_timer_ms;
    task->delay = delay;
    task->running = 1;
}

uint8_t timer_task_check(timer_task_t* task)
{
    if(!task->running) {
        return 0;
    }
    
    if((g_timer_ms - task->start_time) >= task->delay) {
        task->running = 0;
        return 1;
    }
    
    return 0;
}

/**
  * @brief  基准定时器更新函数，在定时器中断中调用
  * @param  无
  * @retval 无
  */
void timer_base_update(void)
{
    g_timer_ms++;  // 时基计数器加1
}

// 定时器中断处理函数
void TIM3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void TIM3_IRQHandler(void)
{
    if(TIM_GetITStatus(BASE_TMR, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(BASE_TMR, TIM_IT_Update);  // 先清除中断标志
        timer_base_update();  // 调用基准定时器更新函数
    }
}











