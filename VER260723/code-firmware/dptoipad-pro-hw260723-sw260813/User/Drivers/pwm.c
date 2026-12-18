#include "pwm.h"

// 定义亮度控制全局变量
brightness_ctrl_t brightness_ctrl = {
    .current_brightness = 255,  // 使用默认亮度值（LEVEL_6的值）
    .direction = BRIGHTNESS_DIR_DOWN,  // 保留方向控制
    .second_history_value = 255,  // 初始化为当前亮度值
    .last_saved_brightness = 255  // 初始化为当前亮度值
};

void pwm_init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure={0};
    TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure={0};
    TIM_OCInitTypeDef TIM_OCInitStructure={0};
    
    // 1. 使能时钟
    // 注意：TIM2 挂载在 APB1 总线上，而 GPIO 和 AFIO 挂载在 APB2 总线上
    // 所以不能像 Demo (TIM1) 那样在一条语句中同时开启
    RCC_APB1PeriphClockCmd(PWM_TIM_CLK, ENABLE); // 开启 TIM2 时钟
    RCC_APB2PeriphClockCmd(PWM_GPIO_CLK | RCC_APB2Periph_AFIO, ENABLE); // 开启 GPIO 和 AFIO 时钟
    
    // 2. 配置重映射 (PC0 -> TIM2_CH4)
    GPIO_PinRemapConfig(PWM_REMAP, ENABLE);

    // 3. 配置GPIO
    GPIO_InitStructure.GPIO_Pin = PWM_PIN;          
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;        
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(PWM_GPIO, &GPIO_InitStructure);
    
    // 4. 配置定时器基本参数
    TIM_TimeBaseInitStructure.TIM_Period = PWM_PERIOD - 1;
    TIM_TimeBaseInitStructure.TIM_Prescaler = PWM_PRESCALER;
    TIM_TimeBaseInitStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInitStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(PWM_TIM, &TIM_TimeBaseInitStructure);
    
    // 5. 配置PWM模式
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_Pulse = 0;
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;
    TIM_OC4Init(PWM_TIM, &TIM_OCInitStructure); // TIM2_CH4 对应 OC4

    // TIM2 是高级定时器，必须开启主输出使能 (MOE)
    TIM_CtrlPWMOutputs(PWM_TIM, ENABLE);
    
    TIM_OC4PreloadConfig(PWM_TIM, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(PWM_TIM, ENABLE);
    
    // 6. 使能定时器
    TIM_Cmd(PWM_TIM, ENABLE);
}

// PWM占空比设置函数
void set_pwm_duty(uint8_t duty)
{    
    TIM_SetCompare4(PWM_TIM, duty);
}

// PWM输出使能
void pwm_output_enable(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    
    // 确保AFIO时钟开启
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO, ENABLE);
    
    // 配置为复用推挽输出模式
    GPIO_InitStructure.GPIO_Pin = PWM_PIN;          
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;        
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(PWM_GPIO, &GPIO_InitStructure);
    
    // 使能定时器和PWM输出
    TIM_CtrlPWMOutputs(PWM_TIM, ENABLE); // 确保主输出使能
    TIM_CCxCmd(PWM_TIM, TIM_Channel_4, TIM_CCx_Enable);
    TIM_Cmd(PWM_TIM, ENABLE);
}

// PWM输出禁用
void pwm_output_disable(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    
    // 禁用PWM输出和定时器
    TIM_CtrlPWMOutputs(PWM_TIM, DISABLE); // 关闭主输出
    TIM_CCxCmd(PWM_TIM, TIM_Channel_4, TIM_CCx_Disable);
    TIM_Cmd(PWM_TIM, DISABLE);
    
    // 配置为普通推挽输出并设置为低电平
    GPIO_InitStructure.GPIO_Pin = PWM_PIN;          
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;        
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(PWM_GPIO, &GPIO_InitStructure);
    GPIO_ResetBits(PWM_GPIO, PWM_PIN);
}
