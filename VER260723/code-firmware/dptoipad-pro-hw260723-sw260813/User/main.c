#include "Drivers/board.h"
#include "board.h"
#include "debug.h"
#include "flash.h"
#include "key.h"
#include "led.h"
#include "pwm.h"
#include "timer.h"
#include "usbd_compatibility_hid.h"
#include <ch32x035_usbfs_device.h>
#include <string.h>

//=================================================================================================
#define HPD_DETECT_TIMEOUT 200     // HPD检测超时时间，单位ms
#define HPD_CHECK_LED_ON_TIME 200  // LED亮时间，单位ms
#define HPD_CHECK_LED_OFF_TIME 200 // LED灭时间，单位ms
#define LCD_BL_DELAY_TIME 300      // 背光延时使能时间，单位10ms（0.1秒）
#define KEY_SCAN_CYCLE_MS 10       // 按键扫描周期，单位ms

brightness_save_state_t save_state = SAVE_STATE_IDLE;

#define POWER_ON_CHECK_TIME 100 // 上电检查时间，单位10ms（1秒）
#define POWER_STATE_OFF 0
#define POWER_STATE_ON 1
uint8_t power_state = POWER_STATE_OFF; // 修改初始状态为关闭状态
uint8_t led_is_on = 1; // 决定睡眠是否闪烁，运行是否常亮，其它led不受影响。
uint8_t power_on_check_active = 0;        // 上电检查活动标志
volatile uint8_t heartbeat_timeout = 0;   // 心跳超时计数器
volatile uint8_t host_active_flag = 0;    // 是否检测到过主机心跳
volatile uint8_t wake_up_by_key_flag = 0; // 是否是由按键唤醒的
uint8_t bl_status_by_heartbeat = 1;       // 心跳控制的背光状态 (1:开启, 0:关闭)
#define HEARTBEAT_TIMEOUT_SEC 1           // 心跳超时时间 (秒)

static key_state_t bright_key_state;
timer_task_t key_timer;             // 按键扫描定时器任务
timer_task_t brightness_save_timer; // 亮度保存检查定时器任务
timer_task_t power_on_check_timer;  // 上电按键检查定时器任务
timer_task_t lcd_bl_delay_timer;    // 背光延时使能定时器任务
timer_task_t heartbeat_check_timer; // 心跳检测定时器任务
static timer_task_t sleep_timer;    // Unused in this version

//=================================================================================================
// Forward Declarations
static void task_run(void);
static void task_sleep(void);
static void power_on_check_timeout(void);

void usb_hid_init(void) {
  USBFS_RCC_Init();
  USBFS_Device_Init(ENABLE, PWR_VDD_SupplyVoltage());
}
// 硬件板级初始化：负责所有没有独立驱动的GPIO初始化
void board_gpio_init(void) {
  GPIO_InitTypeDef GPIO_InitStructure = {0};

  // 1. 开启时钟 (GPIOA, GPIOB)
  RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

  // 2. HPDI (PA4) - Input
  GPIO_InitStructure.GPIO_Pin = HPDI_PIN;
  GPIO_InitStructure.GPIO_Mode =
  GPIO_Mode_IN_FLOATING; // 外部有下拉电阻，改为浮空输入
  GPIO_Init(HPDI_GPIO, &GPIO_InitStructure);

  // 3. HPDO (PA3) - Output
  GPIO_InitStructure.GPIO_Pin = HPDO_PIN;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
  GPIO_Init(HPDO_GPIO, &GPIO_InitStructure);
  HPDO_Low(); // 默认低电平

  // 4. BLEN (PB3) - Output
  GPIO_InitStructure.GPIO_Pin = BL_PIN;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
  GPIO_Init(BL_GPIO, &GPIO_InitStructure);
  LCD_BL_OFF(); // 默认关闭背光

  // 5. LCDVCC (PB6) - Output
  GPIO_InitStructure.GPIO_Pin = LVC_PIN;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
  GPIO_Init(LVC_GPIO, &GPIO_InitStructure);
  VCC_LCD_OFF(); // 默认关闭LCD电源

  // 6. PA_EN (PB12) - Output
  GPIO_InitStructure.GPIO_Pin = PA_EN_PIN;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
  GPIO_Init(PA_EN_GPIO, &GPIO_InitStructure);
  PA_EN_Low(); // 默认关闭

  // 7. USB_EN (PB9) - Output
  GPIO_InitStructure.GPIO_Pin = USB_EN_PIN;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
  GPIO_Init(USB_EN_GPIO, &GPIO_InitStructure);
  USB_PWR_OFF(); // 默认关闭
}

//============================================================================================================
void brightness_init(void) {
  brightness_ctrl.current_brightness = load_brightness_from_flash_balanced();
  brightness_ctrl.direction = BRIGHTNESS_DIR_UP;
  brightness_ctrl.last_saved_brightness =
      brightness_ctrl.current_brightness; // 同步亮度值，防止误触发保存
  save_state = SAVE_STATE_IDLE; // 重置亮度保存状态机，防止上电后误触发
  // set_pwm_duty(brightness_ctrl.current_brightness);
  // LCD_BL_ON(); // 使能背光
}

//============================================================================================================
void power_control(uint8_t state) /* 电源控制函数 */
{
  uint32_t timeout_count;

  if (state == POWER_STATE_ON) {
    VCC_LCD_ON(); // 开启LCD电源，总电源控制本项目不再使用

    timeout_count = HPD_DETECT_TIMEOUT * 1000; // 等待LCD就绪并检查HPD
    while (timeout_count--) {
      if (LCD_HPD_READ()) {
        break;
      }
      __NOP();
    }

    if (!LCD_HPD_READ()) // 如果超时后仍无HPD信号，进入故障指示循环
    {
      VCC_LCD_OFF();
      while (1) // HPD故障指示循环 - 快速闪烁提示故障
      {
        LED_ON();
        Delay_Ms(HPD_CHECK_LED_ON_TIME);
        LED_OFF();
        Delay_Ms(HPD_CHECK_LED_OFF_TIME);
      }
    } else {
      HPDO_High(); // 使能HPDO
    }

    pwm_init();                                       // 初始化PWM
    set_pwm_duty(brightness_ctrl.current_brightness); // 先将亮度设为当前亮度
    timer_task_start(&lcd_bl_delay_timer,LCD_BL_DELAY_TIME); // 启动背光延时定时器
    USB_PWR_ON(); // 使能USB电源
    Delay_Ms(10);
    PA_EN_High(); // 使能扬声器
    usb_hid_init(); // 启动USB HID

    power_state = POWER_STATE_ON;
    save_state = SAVE_STATE_IDLE; // 防止亮度保存状态机误触发
    brightness_ctrl.last_saved_brightness = brightness_ctrl.current_brightness;

    led_set_steady(); // 设置LED为常亮状态

    // 初始化心跳检测状态
    host_active_flag = 0;
    wake_up_by_key_flag = 0;
    bl_status_by_heartbeat = 1;
    heartbeat_timeout = 0;
    timer_task_start(&heartbeat_check_timer,
                     1000 / TIMER_BASE_MS); // 启动心跳检测定时器 (1s)
  } else {
    // 检查是否需要保存亮度
    if (brightness_ctrl.current_brightness !=
        brightness_ctrl.last_saved_brightness) {
      save_state =
          SAVE_STATE_IDLE; // 如果当前正在执行延时保存，清除保存状态机的状态
      brightness_save_timer.running = 0; // 确保定时器停止

      if (LCD_HPD_READ() &&
          save_brightness_to_flash_balanced(
              brightness_ctrl.current_brightness)) // 直接执行保存
      {
        //
        brightness_ctrl.last_saved_brightness =
            brightness_ctrl.current_brightness;
        LED_FLASH_QUICK_NON_BLOCKING(2); // 保持闪烁提示
      }
    }
    HPDO_Low();           // 禁用HPDO
    Delay_Ms(200);        // 等待HPDO稳定
    PA_EN_Low();      // 关闭扬声器
    USB_PWR_OFF(); // 关闭USB电源
    pwm_output_disable(); // 完全关闭PWM输出
    LCD_BL_OFF();
    VCC_LCD_OFF();

    // 关闭USB，确保设备下线
    USBFS_Device_Init(DISABLE, PWR_VDD_SupplyVoltage());
    USBFS_DevEnumStatus = 0; // 清除枚举状态标志

    power_state = POWER_STATE_OFF;
    lcd_bl_delay_timer.running = 0;    // 确保背光延时定时器停止
    heartbeat_check_timer.running = 0; // 停止心跳检测定时器
  }
}

//============================================================================================================
static void task_run(void) /* 运行任务处理函数 */
{
   uint32_t timeout_count;
    // 心跳检测逻辑
  if (timer_task_check(&heartbeat_check_timer)) {
    timer_task_start(&heartbeat_check_timer,
                     1000 / TIMER_BASE_MS); // 重启定时器

    if (host_active_flag) // 只有在检测到过主机后才执行超时判断
    {
      heartbeat_timeout++;
      if (heartbeat_timeout > HEARTBEAT_TIMEOUT_SEC) {
        if (wake_up_by_key_flag) {
          // 如果是按键唤醒后超时，说明上位机未恢复，解除上位机接管，恢复普通模式
          host_active_flag = 0;
          wake_up_by_key_flag = 0;
          // 保持背光开启
        } else if (bl_status_by_heartbeat) // 如果当前是开启状态，则关闭
        {
          pwm_output_disable();
          LCD_BL_OFF();
          HPDO_Low(); // 默认低电平
          VCC_LCD_OFF();
          bl_status_by_heartbeat = 0;
        }
      } else {
        if (!bl_status_by_heartbeat) // 如果当前是关闭状态，且心跳恢复，则开启
        {
          VCC_LCD_ON();
          timeout_count = HPD_DETECT_TIMEOUT * 1000; // 等待LCD就绪并检查HPD
          while (timeout_count--) {
            if (LCD_HPD_READ()) {
              break;
            }
            __NOP();
          }

          if (!LCD_HPD_READ()) // 如果超时后仍无HPD信号，进入故障指示循环
          {
            VCC_LCD_OFF();
            while (1) // HPD故障指示循环 - 快速闪烁提示故障
            {
              LED_ON();
              Delay_Ms(HPD_CHECK_LED_ON_TIME);
              LED_OFF();
              Delay_Ms(HPD_CHECK_LED_OFF_TIME);
            }
          } else {
            HPDO_High(); // 使能HPDO
          }

          pwm_output_enable();
          set_pwm_duty(brightness_ctrl.current_brightness); // 恢复亮度
          LCD_BL_ON();
          bl_status_by_heartbeat = 1;
        }
      }
    }
  }

  if (lcd_bl_delay_timer.running &&
      timer_task_check(&lcd_bl_delay_timer)) // 检查背光延时定时器
  {
    pwm_output_enable(); // 启用PWM输出
    LCD_BL_ON();         // 打开背光电路
    lcd_bl_delay_timer.running = 0;
  }

  if (USBFS_DevEnumStatus) // 枚举状态
  {
    HID_Set_Report_Deal(); // 处理 HID 命令（如心跳、亮度设置）
    HID_Data_Process();    // 处理接收到的 HID 数据包
  }
  if (!power_on_check_active &&
      !key_timer.running) // 在上电检查活动期间不进行按键扫描
  {
    timer_task_start(&key_timer, KEY_SCAN_CYCLE_MS / TIMER_BASE_MS);
    scan_key(&bright_key_state); // 使用key.c的扫描函数

    // 唤醒逻辑：如果因心跳超时导致背光关闭，任意按键唤醒
    if ((bright_key_state.click_flag || bright_key_state.long_start_flag ||
         bright_key_state.long_hold_flag) &&
        !bl_status_by_heartbeat) {
      pwm_output_enable();
      set_pwm_duty(brightness_ctrl.current_brightness); // 恢复亮度
      LCD_BL_ON();
      bl_status_by_heartbeat = 1;
      heartbeat_timeout = 0;   // 重置超时计数
      wake_up_by_key_flag = 1; // 标记由按键唤醒

      // 消耗掉按键事件，仅做唤醒用途
      bright_key_state.click_flag = 0;
      bright_key_state.long_start_flag = 0;
      bright_key_state.long_hold_flag = 0;
    }

    if (bright_key_state.click_flag) // 处理按键事件
    {
      power_control(POWER_STATE_OFF);  // 短按切换到睡眠状态
      bright_key_state.click_flag = 0; // 只清除当前用到的标志位
    } else if (bright_key_state.long_start_flag) {
      // 标记正在调整亮度
      // is_adjusting_brightness = 1;
      if (brightness_ctrl.current_brightness >=
          BRIGHTNESS_MAX) // 在长按开始时判断是否需要切换方向
      {
        brightness_ctrl.direction = BRIGHTNESS_DIR_DOWN;
      } else if (brightness_ctrl.current_brightness <= BRIGHTNESS_MIN) {
        brightness_ctrl.direction = BRIGHTNESS_DIR_UP;
      }

      bright_key_state.long_start_flag = 0;
    } else if (bright_key_state.long_hold_flag) {
      if (brightness_ctrl.direction == BRIGHTNESS_DIR_UP) // 长按保持时调整亮度
      {
        if (brightness_ctrl.current_brightness < BRIGHTNESS_MAX) {
          brightness_ctrl.current_brightness += 1;
          if (brightness_ctrl.current_brightness > BRIGHTNESS_MAX)
            brightness_ctrl.current_brightness = BRIGHTNESS_MAX;
          set_pwm_duty(brightness_ctrl.current_brightness);

          if (brightness_ctrl.current_brightness >=
              BRIGHTNESS_MAX) // 到达最大值时闪烁提示
          {
            LED_FLASH_QUICK_NON_BLOCKING(3);
          }
        }
      } else {
        if (brightness_ctrl.current_brightness > BRIGHTNESS_MIN) {
          brightness_ctrl.current_brightness -= 1;
          if (brightness_ctrl.current_brightness < BRIGHTNESS_MIN)
            brightness_ctrl.current_brightness = BRIGHTNESS_MIN;
          set_pwm_duty(brightness_ctrl.current_brightness);
          if (brightness_ctrl.current_brightness <=
              BRIGHTNESS_MIN) // 到达最小值时闪烁提示
          {
            LED_FLASH_QUICK_NON_BLOCKING(3);
          }
        }
      }
      bright_key_state.long_hold_flag = 0;
    }

    switch (save_state) // 保存状态机处理，与按键扫描在同一个时间周期执行
    {
    case SAVE_STATE_IDLE:
      if (brightness_ctrl.current_brightness !=
          brightness_ctrl
              .last_saved_brightness) // 检测亮度是否发生变化 使用亮度值比较
      {

        brightness_ctrl.second_history_value =
            brightness_ctrl.current_brightness; // 记录当前亮度作为第二历史值
        save_state = SAVE_STATE_WAITING;        // 进入等待状态
      }
      break;

    case SAVE_STATE_WAITING:
      // 如果正在调整亮度，不执行保存逻辑
      // if (is_adjusting_brightness) {
      // break;
      //}
      if (GPIO_ReadInputDataBit(BRIGHT_KEY_GPIO, BRIGHT_KEY_PIN) !=
          0) // // 检测到按键可能释放 当前按键物理状态为释放
      {
        save_state = SAVE_STATE_CHECK1; // 进入第一次确认状态
      } else if (brightness_ctrl.current_brightness !=
                 brightness_ctrl.second_history_value) {
        brightness_ctrl.second_history_value =
            brightness_ctrl
                .current_brightness; // 亮度发生变化，更新第二历史值并保持在等待状态
        if (brightness_ctrl.current_brightness ==
            brightness_ctrl
                .last_saved_brightness) // 如果亮度与当前保存的亮度相同，则回到空闲状态
        {
          save_state = SAVE_STATE_IDLE;
        }
      }
      break;

    case SAVE_STATE_CHECK1:
      if (GPIO_ReadInputDataBit(BRIGHT_KEY_GPIO, BRIGHT_KEY_PIN) !=
          0) //  再次确认按键松开（第一次确认）：仍然是释放状态
      {
        save_state = SAVE_STATE_CHECK2; // 进入第二次确认状态
      } else {
        save_state =
            SAVE_STATE_WAITING; // 按键又被按下，可能是抖动，回到等待状态
      }
      break;

    case SAVE_STATE_CHECK2:
      if (GPIO_ReadInputDataBit(BRIGHT_KEY_GPIO, BRIGHT_KEY_PIN) !=
          0) // 再次确认按键松开（第二次确认）：仍然是释放状态
      {
        timer_task_start(&brightness_save_timer,
                         BRIGHTNESS_SAVE_DELAY); // 三次确认按键释放，启动定时器
        save_state = SAVE_STATE_DELAY;
      } else {
        save_state =
            SAVE_STATE_WAITING; // 按键又被按下，可能是抖动，回到等待状态
      }
      break;

    case SAVE_STATE_DELAY:

      if (timer_task_check(&brightness_save_timer)) // 定时器到期检查
      {
        // 定时器到期，再次检查亮度是否与第二历史值一致
        if (brightness_ctrl.current_brightness ==
                brightness_ctrl.second_history_value &&
            brightness_ctrl.current_brightness !=
                brightness_ctrl.last_saved_brightness) {
          save_state = SAVE_STATE_SAVING; // 亮度稳定且需要保存，进入保存状态
        } else {
          save_state = SAVE_STATE_IDLE; // 亮度已变化或不需要保存，回到初始状态
        }
      } else if (brightness_ctrl.current_brightness !=
                 brightness_ctrl.second_history_value) {
        brightness_ctrl.second_history_value =
            brightness_ctrl
                .current_brightness; // 延时过程中亮度又变化了，回到等待状态
        save_state = SAVE_STATE_WAITING;
      }
      break;

    case SAVE_STATE_SAVING:
      if (LCD_HPD_READ()) // 亮度保存时的HPD检查
      {
        if (save_brightness_to_flash_balanced(
                brightness_ctrl.current_brightness)) {
          brightness_ctrl.last_saved_brightness =
              brightness_ctrl.current_brightness; // 更新保存的亮度值
          LED_FLASH_QUICK_NON_BLOCKING(2);        // 保存成功，闪烁2次
        } else {
          LED_FLASH_QUICK_NON_BLOCKING(4); // 保存失败，闪烁4次提示错误
        }
      }
      save_state = SAVE_STATE_IDLE;
      break;

    default:
      save_state = SAVE_STATE_IDLE;
      break;
    }

    timer_task_start(&key_timer, KEY_SCAN_CYCLE_MS / TIMER_BASE_MS); // 10ms周期
  }

  timer_task_check(&key_timer);

  if (bright_key_state.release_flag) // 在按键释放时只清除标志，不做其他处理
  {
    // is_adjusting_brightness = 0;
    bright_key_state.release_flag = 0;

    // 确保在保存亮度前激活保存状态机，避免跳变
    if (save_state == SAVE_STATE_IDLE &&
        brightness_ctrl.current_brightness !=
            brightness_ctrl.last_saved_brightness) {
      brightness_ctrl.second_history_value = brightness_ctrl.current_brightness;
      save_state = SAVE_STATE_WAITING;
    }
  }
}

//============================================================================================================
static void task_sleep(void) /* 睡眠任务处理函数 */
{
  if (timer_task_check(&key_timer) || !key_timer.running) {
    timer_task_start(&key_timer, KEY_SCAN_CYCLE_MS / TIMER_BASE_MS);
    scan_key(&bright_key_state); // 使用key.c的扫描函数

    if (bright_key_state.click_flag) // 处理按键事件
    {
      power_control(POWER_STATE_ON); // 短按切换到运行状态
      clear_key_flags(&bright_key_state);
    }
  }
}

//=================================================================================================
static void power_on_check_timeout(void) // 上电按键检查定时器回调
{
  if (GPIO_ReadInputDataBit(BRIGHT_KEY_GPIO, BRIGHT_KEY_PIN) ==
      0) // 按键仍然按下
  {
    led_is_on = !led_is_on; // 切换LED状态

    if (save_to_flash(FLASH_LED_STATUS_ADDR, led_is_on)) // 保存新LED状态到Flash
    {
      LED_FLASH_QUICK_NON_BLOCKING(2); // 保存成功闪烁提示
    }

    save_state =
        SAVE_STATE_IDLE; // 如果按键仍然按下，重置亮度保存状态机，防止误触发
    brightness_ctrl.last_saved_brightness =
        brightness_ctrl.current_brightness; // 等待按键释放后再允许亮度保存
  }

  power_on_check_active = 0;        // 清除上电检查活动标志
  power_on_check_timer.running = 0; // 停止定时器
}

//=================================================================================================
void sleep_check(void) // 无信号关闭背光
{}

//=================================================================================================
int main(void) {
  NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
  SystemCoreClockUpdate();
  Delay_Init();

  board_gpio_init();
  key_gpio_init(); // 确保硬件初始化
  led_state_init();
  timer_base_init();
  init_key(&bright_key_state, BRIGHT_KEY_GPIO, BRIGHT_KEY_PIN);
  pwm_init();

  brightness_init();

  memset(&key_timer, 0, sizeof(key_timer));
  memset(&brightness_save_timer, 0, sizeof(brightness_save_timer));
  memset(&power_on_check_timer, 0, sizeof(power_on_check_timer));
  memset(&lcd_bl_delay_timer, 0, sizeof(lcd_bl_delay_timer));
  memset(&heartbeat_check_timer, 0, sizeof(heartbeat_check_timer));
  memset(&sleep_timer, 0, sizeof(sleep_timer));

  led_is_on = load_from_flash(FLASH_LED_STATUS_ADDR);
  if (led_is_on == 0xFF)
    led_is_on = 1; // 默认开启
  // led_is_on = 1;
  if (GPIO_ReadInputDataBit(BRIGHT_KEY_GPIO, BRIGHT_KEY_PIN) == 0) {
    power_on_check_active = 1; // 启动上电检查定时器，只执行一次
    timer_task_start(&power_on_check_timer, POWER_ON_CHECK_TIME);
  }

  timer_task_start(&sleep_timer, 50); // 启动睡眠检查定时器

  while (1) {
    if (power_state == POWER_STATE_OFF) {
      led_set_sleep_blink(); // 在睡眠状态下设置LED闪烁
      task_sleep();
    } else {
      led_set_steady(); // 运行状态，设置LED常亮
      task_run();
    }

    led_flash_process(); // 处理LED闪烁任务

    if (power_on_check_timer.running &&
        timer_task_check(&power_on_check_timer)) // 检查上电定时器是否到期
    {
      power_on_check_timeout(); // 执行超时回调
    }

    if (power_state == POWER_STATE_ON && timer_task_check(&sleep_timer)) {
      sleep_check(); // 无信号关闭背光
      timer_task_start(&sleep_timer,
                       50); // 重新启动睡眠检查定时器（每500ms执行一次）
    }
  }
}
