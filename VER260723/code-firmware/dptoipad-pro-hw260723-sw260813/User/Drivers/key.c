#include "key.h"


// 按键扫描函数
void scan_key(key_state_t *key)
{
    uint8_t current_state;
    current_state = GPIO_ReadInputDataBit(key->gpio, key->pin); // 获取当前按键状态

    if (current_state != key->last_state) // 当前状态与上次状态不同
    {
        if (current_state == KEY_UP) // 按键抬起时产生释放标志
        {
            key->release_flag = 1;

            if (!key->long_flag && key->count < KEY_LONG_TIME) // 只有在未进入长按状态时，才认为是短按
            {
                key->click_flag = 1;
            }
        }

        key->count = 0;                  // 计数器清零
        key->last_state = current_state; // 记录当前状态

        if (current_state == KEY_DOWN) // 按键按下时清除长按标志
        {
            key->long_flag = 0;
            key->click_flag = 0; // 按下时清除点击标志
            key->long_start_flag = 0; // 清除长按开始标志
            key->long_hold_flag = 0;  // 清除长按保持标志
        }
    }
    else
    {
        // 计数器累加
        if (key->count < 65535)
        {
            key->count++;
        }

        // 按键消抖
        if (key->count >= KEY_FILTER_TIME)
        {
            key->state = current_state; // 更新按键状态

            // 按键按下
            if (key->state == KEY_DOWN)
            {
                if (key->count >= KEY_LONG_TIME) // 达到长按时间
                {
                    key->long_flag = 1;  // 设置长按标志
                    
                    // 修改：在长按期间添加重复触发
                    if (key->count > KEY_LONG_TIME && key->count % KEY_HOLD_INTERVAL == 0)
                    {
                        key->long_hold_flag = 1; // 每隔 KEY_HOLD_INTERVAL 设置长按保持标志
                    }
                }
                // 长按开始事件
                else if (key->count == KEY_LONG_START_TIME && !key->long_start_flag)
                {
                    key->long_start_flag = 1;
                }
            }
        }
    }
}

// 清除按键标志（新增）
void clear_key_flags(key_state_t *key)
{
    key->click_flag = 0;
    key->long_flag = 0;
    key->release_flag = 0;
    key->long_start_flag = 0;
    key->long_hold_flag = 0;
}
// 硬件初始化
void key_gpio_init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    RCC_APB2PeriphClockCmd(BRIGHT_KEY_GPIO_CLK, ENABLE);
    
    GPIO_InitStructure.GPIO_Pin = BRIGHT_KEY_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; // 上拉输入
    GPIO_Init(BRIGHT_KEY_GPIO, &GPIO_InitStructure);
}


// 初始化按键（新增）
void init_key(key_state_t *key, GPIO_TypeDef *gpio, uint32_t pin)
{
    key->gpio = gpio;
    key->pin = pin;
    key->state = KEY_UP;
    key->last_state = KEY_UP;
    key->count = 0;
    key->click_flag = 0;
    key->long_flag = 0;
    key->release_flag = 0;
    key->long_start_flag = 0;
    key->long_hold_flag = 0;
}
