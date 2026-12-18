#ifndef __BOARD_H
#define __BOARD_H

#include "debug.h"

// HPDI (Hot Plug Detect Input) - PA4
#define HPDI_GPIO           GPIOA
#define HPDI_GPIO_CLK       RCC_APB2Periph_GPIOA
#define HPDI_PIN            GPIO_Pin_4
#define LCD_HPD_READ()      GPIO_ReadInputDataBit(HPDI_GPIO, HPDI_PIN)

// HPDO (Hot Plug Detect Output) - PA3
#define HPDO_GPIO           GPIOA
#define HPDO_GPIO_CLK       RCC_APB2Periph_GPIOA
#define HPDO_PIN            GPIO_Pin_3
#define HPDO_High()         GPIO_SetBits(HPDO_GPIO, HPDO_PIN)
#define HPDO_Low()          GPIO_ResetBits(HPDO_GPIO, HPDO_PIN)

// BLEN (Backlight Enable) - PB3
#define BL_GPIO             GPIOB
#define BL_GPIO_CLK         RCC_APB2Periph_GPIOB
#define BL_PIN              GPIO_Pin_3
#define LCD_BL_ON()         GPIO_SetBits(BL_GPIO, BL_PIN)
#define LCD_BL_OFF()        GPIO_ResetBits(BL_GPIO, BL_PIN)

// LCDVCC (LCD Power) - PB6
#define LVC_GPIO            GPIOB
#define LVC_GPIO_CLK        RCC_APB2Periph_GPIOB
#define LVC_PIN             GPIO_Pin_6
#define VCC_LCD_ON()        GPIO_ResetBits(LVC_GPIO, LVC_PIN) // 低电平开启
#define VCC_LCD_OFF()       GPIO_SetBits(LVC_GPIO, LVC_PIN)   // 高电平关闭

// PA(Power Amplifier Enable)  - PB12
#define PA_EN_GPIO            GPIOB
#define PA_EN_GPIO_CLK        RCC_APB2Periph_GPIOB
#define PA_EN_PIN             GPIO_Pin_12
#define PA_EN_High()    GPIO_SetBits(PA_EN_GPIO, PA_EN_PIN)
#define PA_EN_Low()     GPIO_ResetBits(PA_EN_GPIO, PA_EN_PIN)

#define USB_EN_GPIO            GPIOB
#define USB_EN_GPIO_CLK        RCC_APB2Periph_GPIOB
#define USB_EN_PIN             GPIO_Pin_9
#define USB_PWR_ON()       GPIO_ResetBits(USB_EN_GPIO, USB_EN_PIN)  //HIGH=OFF,LOW=ON
#define USB_PWR_OFF()      GPIO_SetBits(USB_EN_GPIO, USB_EN_PIN) 

// 亮度保存延时
#define BRIGHTNESS_SAVE_DELAY     300  /* 亮度保存延时时间，单位10ms (300 = 3秒)
                                        修改此值可调整亮度改变后到保存的等待时间
                                        例如：100表示1秒，200表示2秒，以此类推 */

void power_control(uint8_t state);
void board_gpio_init(void);

// 导出主循环中的状态变量供 USB 模块使用
typedef enum
{
    SAVE_STATE_IDLE,    
    SAVE_STATE_WAITING, 
    SAVE_STATE_CHECK1,  
    SAVE_STATE_CHECK2,  
    SAVE_STATE_DELAY,   
    SAVE_STATE_SAVING   
} brightness_save_state_t;

extern brightness_save_state_t save_state;

#endif
