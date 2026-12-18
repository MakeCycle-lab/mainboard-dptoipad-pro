/**
  ******************************************************************************
  * @file    flash.h
  * @brief   Flash操作功能头文件
  ******************************************************************************
  */

#ifndef __FLASH_H__
#define __FLASH_H__

#ifdef __cplusplus
extern "C" {
#endif

/* 包含头文件 */
#include "debug.h"
#include "pwm.h"
#include "ch32x035_flash.h" // 添加CH32X035 Flash头文件

/* 定义硬件相关的Flash擦除状态值 */
#define FLASH_ERASED_WORD         0xFFFFFFFF   // 32位读取时的擦除状态
#define FLASH_ERASED_HALF_WORD    0xFFFF       // 16位读取时的擦除状态
#define FLASH_ERASED_BYTE_EVEN    0xFF         // 偶地址8位读取时的擦除状态
#define FLASH_ERASED_BYTE_ODD     0xFF         // 奇地址8位读取时的擦除状态

/* 定义FLASH操作相关常量 - 适配CH32X035 (62KB Code Flash) */
/* Code Flash范围: 0x0800 0000 - 0x0800 F7FF (0x0800 F800开始为Vendor Bytes) */
/* 使用Fast Page Programming (256 Bytes) */

/*
 * CH32X035 Flash 编程模式分析总结：
 *
 * 1. 普通编程 (Standard Programming):
 *    - 擦除单位：标准页 (1KB)。
 *    - 编程单位：半字 (16-bit) 或 字 (32-bit)。
 *    - 特点：操作简单，不需要 Buffer，直接写地址。
 *    - 缺点：擦除粒度大 (1KB)，编程速度相对较慢。
 *
 * 2. 快速编程 (Fast Programming) - 本驱动主要采用此模式:
 *    - 擦除单位：快速页 (256 Bytes)。
 *    - 编程单位：页 (256 Bytes)。必须通过 Page Buffer 进行操作。
 *    - 特点：擦除粒度小，编程速度快，适合频繁的数据存储和固件更新。
 *    - 流程：Unlock_Fast -> BufReset -> BufLoad (填充数据) -> ProgramPage_Fast -> Lock。
 *
 * 3. 快速编程注意事项 & 条件:
 *    - 【缓冲区机制】：快速编程是基于 64个字 (256字节) 的缓冲区进行的。
 *    - 【必须重置】：每次编程前必须调用 FLASH_BufReset() 重置缓冲区。
 *    - 【数据填充】：
 *         如果需要全页写入，需填满 64 个字。
 *         如果只需修改部分数据（累积写入），未修改的缓冲区位置必须填充 0xFFFFFFFF。
 *         (Flash 只能将 1 写为 0，写入 0xFFFFFFFF 不会改变 Flash 中原有的数据)。
 *    - 【对齐要求】：地址必须 4 字节对齐。
 *    - 【擦除要求】：写入前必须确保目标区域已擦除（为 0xFF）。虽然支持多次写入同一页（累积写入），但前提是只能将 1 变 0。
 *    - 【Code Flash 范围】：0x0800 0000 - 0x0800 F7FF。F800 之后为厂商配置区，严禁操作。
 */

#define FLASH_PAGE_SIZE           256          /* 快速编程页大小：256字节 */
#define FLASH_SECTOR_SIZE         256          /* 使用快速擦除页作为扇区单位 */

/* 亮度存储页地址，使用倒数第一个256字节页 */
#define FLASH_BRIGHTNESS_PAGE_ADDR    0x0800F700   
#define BRIGHTNESS_WEAR_LEVELING_SIZE 256         /* 在256字节页内进行磨损均衡 */

/* LED状态存储地址，使用倒数第二个256字节页 */
#define FLASH_LED_STATUS_ADDR         0x0800F600   



/* 亮度保存相关定义 */
#define DEFAULT_BRIGHTNESS        90           /* 默认亮度值 */
#define BRIGHTNESS_SAVE_DELAY     300          /* 亮度保存延时时间，单位10ms (300 = 3秒)
                                                 修改此值可调整亮度改变后到保存的等待时间
                                                 例如：100表示1秒，200表示2秒，以此类推 */




// 亮度保存和加载函数声明
/**
 * @brief 使用磨损均衡的方式保存亮度值到Flash
 * 
 * Flash数据格式：总共使用一个Flash页（FLASH_PAGE_SIZE字节）
 * - 字节0-1：魔术数字（0x55AA），用作有效数据标识
 * - 字节2：  版本号（0x01）
 * - 字节3：  当前写入位置指针
 * - 字节4-7：写入计数器，32位，记录总写入次数
 * - 字节8-N：亮度数据存储区域，轮转写入实现磨损均衡
 * 
 * @param[in] brightness_value 要保存的亮度值（1-255）
 * @return 1-保存成功，0-保存失败
 */
uint8_t save_brightness_to_flash_balanced(uint8_t brightness_value);

/**
 * @brief 从Flash中加载最近保存的亮度值
 * 
 * @param[out] loaded_pwm 保存读取到的亮度值的指针
 * @return 1-加载成功，0-加载失败
 */
uint8_t load_brightness_from_flash_balanced(void);

// 通用 Flash 读写函数
uint8_t save_to_flash(uint32_t addr, uint8_t data);
uint8_t load_from_flash(uint32_t addr);


#ifdef __cplusplus
}
#endif
/*这里注释为CH32X035 RM手册拷贝而来，不要删除。
20.4.2 解除闪存锁 
系统复位后，闪存控制器（FPEC）和FLASH_CTLR 寄存器是被锁定的，不可访问。通过写入序列
到FLASH_KEYR 寄存器可解锁闪存控制器模块。 
解锁序列： 
1） 向FLASH_KEYR寄存器写入KEY1 = 0x45670123（第1步必须是KEY1）； 
2） 向FLASH_KEYR寄存器写入KEY2 = 0xCDEF89AB（第2步必须是KEY2）。 
上述操作必须按序并连续执行，否则属于错误操作，会锁死FPEC模块和FLASH_CTLR寄存器并产
生总线错误，直到下次系统复位。 
闪存控制器（FPEC）和FLASH_CTLR寄存器可以通过将FLASH_CTLR寄存器的“LOCK”位，置1来
再次锁定。 
20.4.3 主存储器标准擦除 
闪存可以按标准页（1K字节）擦除，也可以整片擦除。 
//此处为框图，无法复制
1）检查FLASH_CTLR寄存器LOCK位，如果为1，需要执行“解除闪存锁”操作。 
2）设置FLASH_CTLR寄存器的PER位为‘1’，开启标准页擦除模式。 
3）向FLASH_ADDR 寄存器写入选择擦除的页首地址。 
4）设置FLASH_CTLR寄存器的STRT位为‘1’，启动一次擦除动作。 
5）等待BSY位变为‘0’或FLASH_STATR寄存器的EOP位为‘1’表示擦除结束，将EOP位清0。 
6）读擦除页的数据进行校验。 
7）继续标准页擦除可以重复3-5步骤，结束擦除将PEG位清0。 
注：擦除成功后，字读- 0xFF。

//此处为框图，无法复制
FLASH整片擦除
1）检查FLASH_CTLR寄存器LOCK位，如果为1，需要执行“解除闪存锁”操作。 
2）设置FLASH_CTLR寄存器的MER位为‘1’，开启整片擦除模式。 
3）设置FLASH_CTLR寄存器的STRT位为‘1’，启动擦除动作。 
4）等待BSY位变为‘0’或FLASH_STATR寄存器的EOP位为‘1’表示擦除结束，将EOP位清0。 
5）读擦除页的数据进行校验。 
6）将MER位清0。 
20.4.4 快速编程模式解锁 
通过写入序列到FLASH_MODEKEYR寄存器可解锁快速编程模式操作。解锁后，FLASH_CTLR寄存器
的FLOCK位将清0，表示可以进行快速擦除和编程操作。通过将FLASH_CTLR寄存器的“FLOCK”位软
件置1来再次锁定。 
解锁序列： 
1）向FLASH_MODEKEYR 寄存器写入KEY1 = 0x45670123； 
2）向FLASH_MODEKEYR 寄存器写入KEY2 = 0xCDEF89AB。 
上述操作必须按序并连续执行，否则属于错误操作会锁定，直到下次系统复位才能重新解锁。 
注：快速编程操作需要解除“LOCK”和“FLOCK”两层锁定。 

20.4.5 主存储器快速编程 
快速编程按页（256字节）进行编程。 
1）检查FLASH_CTLR寄存器LOCK位，如果为‘1’，需要执行“解除闪存锁”操作。 
2）检查FLASH_CTLR寄存器FLOCK位，如果为‘1’，需要执行“快速编程模式解锁”操作。 
3）检查FLASH_STATR 寄存器的BSY位，以确认没有其他正在进行的编程操作。 
4）设置FLASH_CTLR寄存器的FTPG位为‘1’，使能快速页编程模式。 
5）设置FLASH_CTLR寄存器的BUFRST 位，执行清除内部256字节缓存区操作。 
6）等待BSY 位变为‘0’或FLASH_STATR寄存器的EOP 位为‘1’表示清除结束，将EOP位清0 
7）使用32位方式向FLASH地址写入数据，例如 
*（uint32_t*）0x8000000 = 0x12345678； 
8）然后设置FLASH_CTLR 寄存器的BUFLOAD 位，执行加载到缓存区。 
9）等待FLASH_STATR 寄存器的WR_BSY为‘0’，写入下个数据。 
10）重复步骤7-9共4次，将16字节数据都加载到缓存区（主要4轮操作地址要连续）。 
11）向FLASH_ADDR 寄存器写入快速编程页的首地址。 
12）设置FLASH_CTLR 寄存器的STRT位为‘1’，启动快速页编程。
13）等待BSY位变为‘0’或FLASH_STATR寄存器的EOP位为‘1’表示一次快速页编程完成，将EOP
位清0。 
14）查询FLASH_STATR 寄存器看是否有错误，或者读编程地址数据校验。 
15）继续快速页编程可以重复5-14步骤，结束编程将FTPG位清0。 
20.4.6 主存储器快速擦除 
快速擦除按页（256字节）进行擦除。 
1）检查FLASH_CTLR寄存器LOCK位，如果为1，需要执行“解除闪存锁”操作。 
2）检查FLASH_CTLR寄存器FLOCK位，如果为1，需要执行“快速编程模式解锁”操作。 
3）检查FLASH_STATR 寄存器的BSY位，以确认没有其他正在进行的编程操作。 
4）设置FLASH_CTLR寄存器的FTER位为‘1’，开启快速页擦除（256字节）模式功能。 
5）向FLASH_ADDR 寄存器写入快速擦除页的首地址。 
6）设置FLASH_CTLR寄存器的STRT位为‘1’，启动一次快速页擦除（256字节）动作。 
7）等待BSY位变为‘0’或FLASH_STATR寄存器的EOP位为‘1’表示擦除结束，将EOP位清0。 
8）查询FLASH_STATR 寄存器看是否有错误，或者读擦除页地址数据校验。 
9）继续快速页擦除可以重复5-8步骤，结束擦除将FTER位清0。 
注：擦除成功后，字读- 0xFF。 
快速擦除按块（32K字节）进行擦除。 
1）检查FLASH_CTLR寄存器LOCK位，如果为1，需要执行“解除闪存锁”操作。 
2）检查FLASH_CTLR寄存器FLOCK位，如果为1，需要执行“快速编程模式解锁”操作。 
3）检查FLASH_STATR 寄存器的BSY位，以确认没有其他正在进行的编程操作。 
4）设置FLASH_CTLR寄存器的BER32位为‘1’，开启快速块擦除（32K字节）模式功能。 
5）向FLASH_ADDR 寄存器写入快速擦除块的首地址。 
6）设置FLASH_CTLR寄存器的STRT位为‘1’，启动一次快速块擦除（32K字节）动作。 
7）等待BSY位变为‘0’或FLASH_STATR寄存器的EOP位为‘1’表示擦除结束，将EOP位清0。 
8）查询FLASH_STATR 寄存器看是否有错误，或者读擦除页地址数据校验。 
9）继续快速页擦除可以重复5-8步骤，结束擦除将BER32位清0。 
注：擦除成功后，字读- 0xFF。
*/
#endif /* __FLASH_H__ */
