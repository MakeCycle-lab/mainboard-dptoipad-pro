#include "flash.h"
#include <string.h>

//============================================================================================================
// Helper function to program a page using Fast Programming Mode (Cumulative Write)
// allowing writing small chunks of data to an already erased (or partially filled) page.
// We fill the buffer with 0xFFFFFFFF (No Operation) except for the data we want to write.
// 
// 参考官方例程 flashmain.c 和 CH32X035RM 手册：
// 1. 解锁 Fast Mode
// 2. Reset Buffer
// 3. Load Buffer (需填充整个 64 words，未修改部分填 0xFFFFFFFF)
// 4. Program Page
// 5. 锁定
static void FLASH_Program_Fast_Cumulative(uint32_t addr, uint32_t *data, uint16_t len_words)
{
    uint32_t page_start_addr = addr & ~(FLASH_PAGE_SIZE - 1);
    uint32_t i;

    FLASH_Unlock_Fast();
    
    // 1. Reset Buffer
    FLASH_BufReset();

    // 2. Load Buffer with 0xFFFFFFFF (Safe value for cumulative write, 1->1 is NOP)
    // We must fill the entire 64-word (256-byte) buffer because ProgramPage writes the whole buffer.
    for (i = 0; i < (FLASH_PAGE_SIZE / 4); i++)
    {
        FLASH_BufLoad(page_start_addr + i * 4, 0xFFFFFFFF);
    }

    // 3. Overwrite with our data
    for (i = 0; i < len_words; i++)
    {
        uint32_t target_addr = addr + i * 4;
        // Ensure we don't overflow the page
        if ((target_addr & ~(FLASH_PAGE_SIZE - 1)) == page_start_addr)
        {
             FLASH_BufLoad(target_addr, data[i]);
        }
    }

    // 4. Program Page
    FLASH_ProgramPage_Fast(page_start_addr);
    
    FLASH_Lock_Fast();
}

static int FLASH_Write(uint32_t addr, uint16_t *data, uint16_t len)
{
    uint16_t i;
    
    // Process data 2 bytes at a time (HalfWord)
    // Since Fast Program works with 32-bit words, we need to construct them.
    for (i = 0; i < len; i++)
    {
        uint32_t current_addr = addr + i * 2;
        uint32_t word_data;
        
        // Handle alignment
        if (current_addr % 4 == 0)
        {
            // Lower half, Upper half default to 0xFFFF
            // 写入低16位，高16位保持0xFFFF（不改变Flash内容）
            word_data = (0xFFFF << 16) | data[i];
        }
        else
        {
            // Upper half, Lower half default to 0xFFFF
            // 写入高16位，低16位保持0xFFFF（不改变Flash内容）
            word_data = ((uint32_t)data[i] << 16) | 0xFFFF;
            
            // Align address to 4 bytes for the programming call
            current_addr -= 2; 
        }

        FLASH_Program_Fast_Cumulative(current_addr, &word_data, 1);
    }

    return 1;
}

//============================================================================================================
// Function to erase a Flash page
static int FLASH_Erase_Page(uint32_t page_addr)
{
    FLASH_Unlock_Fast();
    // 使用快速擦除（256字节/页）
    FLASH_ErasePage_Fast(page_addr);
    FLASH_Lock_Fast();
    return 1;
}

//============================================================================================================
uint8_t save_brightness_to_flash_balanced(uint8_t brightness_value)
{
    uint32_t i;
    uint32_t addr_to_write = 0;

    // 1. Find the next available (erased) slot to write
    // Using BRIGHTNESS_WEAR_LEVELING_SIZE which is 256
    for (i = 0; i < BRIGHTNESS_WEAR_LEVELING_SIZE; i += 2)
    {
        uint32_t current_addr = FLASH_BRIGHTNESS_PAGE_ADDR + i;
        if (*((volatile uint16_t*)current_addr) == FLASH_ERASED_HALF_WORD)
        {
            addr_to_write = current_addr;
            break;
        }
    }

    // 2. If the area is full, erase the page and write to the first slot
    if (addr_to_write == 0)
    {
        if (!FLASH_Erase_Page(FLASH_BRIGHTNESS_PAGE_ADDR))
        {
            return 0; // Erase failed
        }
        addr_to_write = FLASH_BRIGHTNESS_PAGE_ADDR;
    }

    // 3. Write the new brightness value
    uint16_t data_to_write = brightness_value;
    return FLASH_Write(addr_to_write, &data_to_write, 1);
}

//============================================================================================================
uint8_t load_brightness_from_flash_balanced(void)
{
    // 从后往前搜索，找到最后一个有效数据
    for (int i = BRIGHTNESS_WEAR_LEVELING_SIZE - 2; i >= 0; i -= 2)
    {
        uint32_t current_addr = FLASH_BRIGHTNESS_PAGE_ADDR + i;
        uint16_t half_word = *((volatile uint16_t*)current_addr);

        if (half_word != FLASH_ERASED_HALF_WORD) // 找到第一个不是擦除状态的值
        {
            return (uint8_t)(half_word & 0xFF); // 返回亮度值
        }
    }

    // 如果没有找到有效数据，返回默认值
    return DEFAULT_BRIGHTNESS;
}

//============================================================================================================
// 通用 Flash 写入函数 (单字节)
uint8_t save_to_flash(uint32_t addr, uint8_t data)
{
    // 擦除页 (注意：这会擦除整页数据，仅适用于独立页存储单个数据的情况)
    // 如果该页有其他数据，需要先读出再合并写入
    FLASH_Unlock_Fast();
    FLASH_ErasePage_Fast(addr);
    
    // 写入数据
    FLASH_BufReset();
    FLASH_BufLoad(addr, (uint32_t)data); // 写入低8位
    FLASH_ProgramPage_Fast(addr);
    
    FLASH_Lock_Fast();
    
    return 1;
}

// 通用 Flash 读取函数 (单字节)
uint8_t load_from_flash(uint32_t addr)
{
    return *(volatile uint8_t*)addr;
}

//============================================================================================================
uint8_t save_led_state_to_flash(uint8_t led_state)
{
    // 1. 擦除页面 (使用独立的页)
    if (!FLASH_Erase_Page(FLASH_LED_STATUS_ADDR))
    {
        return 0; // 擦除失败
    }

    // 2. 写入新值
    uint16_t data_to_write = led_state;
    return FLASH_Write(FLASH_LED_STATUS_ADDR, &data_to_write, 1);
}

uint8_t load_led_state_from_flash(void)
{
    uint8_t led_state = *((volatile uint8_t*)FLASH_LED_STATUS_ADDR);
    if (led_state == FLASH_ERASED_BYTE_EVEN) // 如果是擦除状态，返回默认值
    {
        return 1; // 默认LED开启
    }
    return led_state;
}
