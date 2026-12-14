/*********************************************************************************************************************
* 文件名称          bsp_oled.c
* 功能说明          OLED 显示封装：模式名称、速度档位、按键状态
*                   屏幕 128x64，8x16 字库，一行最多 16 个字符
********************************************************************************************************************/
#include "zf_common_headfile.h"
#include "app_config.h"
#include "oled_test.h"
#include <stdio.h>

uint8  last_key       = 0;
uint16 display_timer  = 0;

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     把字符串用空格补齐到固定宽度
* 说明         SSD1306 显存不会自动清除，长字串换短字串时会残留
*------------------------------------------------------------------------------------------------------------------*/
static void oled_pad(char *buf, uint8 width)
{
    uint8 len = 0;

    while('\0' != buf[len])
    {
        len++;
    }
    while(len < width)
    {
        buf[len] = ' ';
        len++;
    }
    buf[len] = '\0';
}

char *Mode_Name(run_mode_t mode)
{
    switch(mode)
    {
        case MODE_FORWARD:  return "FORWARD";
        case MODE_REVERSE:  return "REVERSE";
        case MODE_ODD:      return "ODD";
        case MODE_EVEN:     return "EVEN";
        case MODE_BREATH:   return "BREATH";
        case MODE_FLASH:    return "FLASH";
        case MODE_HOLD:     return "HOLD";
        default:            return "NONE";
    }
}

char *Speed_Name(speed_mode_t speed)
{
    switch(speed)
    {
        case SPEED_LOW:     return "LOW";
        case SPEED_HIGH:    return "HIGH";
        default:            return "MID";
    }
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     OLED 初始化（软件 IIC：SCL=P1.5，SDA=P1.4）
*------------------------------------------------------------------------------------------------------------------*/
void My_OLED_Init(void)
{
    /* 总线上下拉在 OLED_Init / OLED_RecoverInit 内统一完成 */
    OLED_Init();
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     OLED 掉线 / 被复位后的自恢复
* 返回         1 = 本次刚完成恢复，主循环需要强制重画；0 = 无需重画
* 说明         健康时只补发 0xAF，不再每 2s 整屏重刷（那会放大软件 I2C 偶发失败）。
*             DisplayOn 失败或已掉线时，走短 settle 的 OLED_RecoverInit。
*------------------------------------------------------------------------------------------------------------------*/
#define OLED_AUTO_RECOVER   1
#define OLED_RECOVER_MS     2000u

extern volatile uint32 g_ms_tick;

uint8 OLED_Watchdog(void)
{
#if OLED_AUTO_RECOVER
    static uint32 last_tick = 0;

    if((uint32)(g_ms_tick - last_tick) < OLED_RECOVER_MS) { return 0; }
    last_tick = g_ms_tick;

    if(OLED_IsReady())
    {
        if(OLED_DisplayOn())
        {
            return 0;                   /* 健康：只保活显示，不强迫重画 */
        }
        /* DisplayOn 失败：落到下面做快速恢复 */
    }

    OLED_RecoverInit();
    if(OLED_IsReady())
    {
        return 1;                       /* 恢复成功：通知主循环重画 */
    }
    return 0;
#else
    return 0;
#endif
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     刷新三行显示
* 返回         1 = 三行都写完且仍在线；0 = 中途掉线或本来就未就绪
*------------------------------------------------------------------------------------------------------------------*/
uint8 OLED_Refresh(run_mode_t mode, speed_mode_t speed, uint8 key)
{
    char str_buf[17];

    if(!OLED_IsReady()) { return 0; }

    sprintf(str_buf, "Mode: %s", Mode_Name(mode));
    oled_pad(str_buf, 14);
    OLED_ShowString(0, 0, str_buf);
    if(!OLED_IsReady()) { return 0; }

    sprintf(str_buf, "Speed: %s", Speed_Name(speed));
    oled_pad(str_buf, 14);
    OLED_ShowString(0, 2, str_buf);
    if(!OLED_IsReady()) { return 0; }

    if(0 != key)
    {
        sprintf(str_buf, "Key State: %d", (uint16)key);
    }
    else
    {
        sprintf(str_buf, "Key State: 0");
    }
    oled_pad(str_buf, 14);
    OLED_ShowString(0, 4, str_buf);
    if(!OLED_IsReady()) { return 0; }

    return 1;
}
