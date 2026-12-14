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
* 参数         buf    待补齐的缓冲区
* 参数         width  目标宽度（字符数）
* 说明         SSD1306 内存不会自动清除，长字串换短字串时会残留，
*              所以每行都按固定宽度重写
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

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     模式名称
*------------------------------------------------------------------------------------------------------------------*/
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

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     速度档位名称
*------------------------------------------------------------------------------------------------------------------*/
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
    /* 先按“上拉输入”打开 STC 内部上拉，再切成开漏。
       逐飞库的 GPO_OPEN_DRAIN 分支只改 PnM1/PnM0，不会置 PxPU；
       模块板载上拉若缺失或虚焊，总线就永远拉不高。 */
    gpio_init(IO_P14, GPI, 1, GPI_PULL_UP);
    gpio_init(IO_P15, GPI, 1, GPI_PULL_UP);
    gpio_init(IO_P14, GPO, 1, GPO_OPEN_DRAIN);
    gpio_init(IO_P15, GPO, 1, GPO_OPEN_DRAIN);

    OLED_Init();
    OLED_Clear();
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     OLED 掉线 / 被复位后的自恢复
* 返回         1 = 本次刚恢复，主循环需要强制重画一次；0 = 无需处理
* 说明         两种“黑屏但程序还在跑”的情况：
*             1) 某次 I2C 收到 NACK -> test_oled_ok = 0 -> 之后所有显示函数静默返回；
*             2) 供电或接触抖一下 -> SSD1306 复位成关显示(0xAE)且显存被清空，
*                此时它照样 ACK，OLED_IsReady() 仍然返回 1，光看标志位发现不了。
*             所以每 OLED_RECOVER_MS 做一次：补发 0xAF 并让主循环重画一遍；
*             真的掉线了就整个重新初始化。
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
        OLED_DisplayOn();                   /* 兜住“被复位成关显示” */
        return 1;                           /* 兜住“显存被清空”：重画一次 */
    }

    OLED_Init();                            /* 真的掉线了：重新初始化 */
    if(OLED_IsReady())
    {
        OLED_Clear();
        return 1;
    }
    return 0;
#else
    return 0;
#endif
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     刷新三行显示
* 参数         mode 运行模式，speed 速度档位，key 按键状态（0 表示已恢复）
*------------------------------------------------------------------------------------------------------------------*/
void OLED_Refresh(run_mode_t mode, speed_mode_t speed, uint8 key)
{
    char str_buf[17];

    sprintf(str_buf, "Mode: %s", Mode_Name(mode));
    oled_pad(str_buf, 14);
    OLED_ShowString(0, 0, str_buf);

    sprintf(str_buf, "Speed: %s", Speed_Name(speed));
    oled_pad(str_buf, 14);
    OLED_ShowString(0, 2, str_buf);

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
}
