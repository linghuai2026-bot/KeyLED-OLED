/*********************************************************************************************************************
* 文件名称          bsp_key.c
* 功能说明          2x3 矩阵按键驱动
*                   1) 行线开漏输出、列线上拉输入，逐行拉低扫描列电平
*                   2) 扫描、消抖、短按/长按判定全部放在 1ms 定时器中断里完成
*                   3) 主循环只通过 Key_Get_Event / Key_Get_LongEvent 取事件，不做延时消抖
********************************************************************************************************************/
#include "zf_common_headfile.h"
#include "app_config.h"

/* 硬件引脚：行 R1/R2，列 C1/C2/C3 */
#define KEY_ROW1    IO_P16
#define KEY_ROW2    IO_P17
#define KEY_COL1    IO_P34
#define KEY_COL2    IO_P33
#define KEY_COL3    IO_P32

/* 事件缓存：中断里写，主循环里取，因此加 volatile */
static volatile uint8 key_short_event = KEY_NONE;
static volatile uint8 key_long_event  = KEY_NONE;

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     一次完整的矩阵扫描（行扫描法）
* 返回         KEY_NONE 无键按下；1~6 对应 R1C1..R2C3
*------------------------------------------------------------------------------------------------------------------*/
static uint8 key_sample(void)
{
    uint8 sample = KEY_NONE;

    /* 第一行拉低，第二行释放，读三列 */
    gpio_set_level(KEY_ROW1, 0);
    gpio_set_level(KEY_ROW2, 1);
    if(0 == gpio_get_level(KEY_COL1))       sample = 1;
    else if(0 == gpio_get_level(KEY_COL2))  sample = 2;
    else if(0 == gpio_get_level(KEY_COL3))  sample = 3;

    /* 第二行拉低，第一行释放，读三列 */
    gpio_set_level(KEY_ROW1, 1);
    gpio_set_level(KEY_ROW2, 0);
    if(0 == gpio_get_level(KEY_COL1))       sample = 4;
    else if(0 == gpio_get_level(KEY_COL2))  sample = 5;
    else if(0 == gpio_get_level(KEY_COL3))  sample = 6;

    /* 扫描结束，两行都释放（开漏输出高 = 高阻） */
    gpio_set_level(KEY_ROW1, 1);
    gpio_set_level(KEY_ROW2, 1);

    return sample;
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     1ms 节拍任务：扫描 + 消抖 + 短按/长按状态机
* 说明         由 My_Timer_Task() 在 TIM0 中断中每 1ms 调用一次
*              消抖：连续 KEY_DEBOUNCE_MS 次采样一致才承认新状态
*              短按：按下后未满 KEY_LONG_MS 就松开，松开瞬间上报一次
*              长按：按住满 KEY_LONG_MS 立即上报（不等松开），随后松开不再上报短按
*------------------------------------------------------------------------------------------------------------------*/
void Key_Tick(void)
{
    static uint8  last_sample = KEY_NONE;   /* 上一次原始采样 */
    static uint8  stable_key  = KEY_NONE;   /* 消抖后的稳定键值 */
    static uint8  pressed_key = KEY_NONE;   /* 当前处于按下状态的键 */
    static uint8  stable_cnt  = 0;          /* 稳定计数 */
    static uint16 hold_ms     = 0;          /* 按住时长 */
    static uint8  long_fired  = 0;          /* 本次按下是否已经报过长按 */
    uint8 sample;

    sample = key_sample();

    /* 采样值变化则重新计时，连续一致达到门限才认为稳定 */
    if(sample != last_sample)
    {
        last_sample = sample;
        stable_cnt  = 0;
    }
    else if(stable_cnt < KEY_DEBOUNCE_MS)
    {
        stable_cnt++;
    }

    if(stable_cnt >= KEY_DEBOUNCE_MS)
    {
        stable_key = sample;
    }

    /* 稳定键值变化：说明松开或换键，此时结算上一次按下的键 */
    if(stable_key != pressed_key)
    {
        if((KEY_NONE != pressed_key) && (0 == long_fired))
        {
            key_short_event = pressed_key;      /* 松开即短按 */
        }
        pressed_key = stable_key;
        hold_ms     = 0;
        long_fired  = 0;
    }

    /* 按住计时，满 800ms 上报长按 */
    if(KEY_NONE != pressed_key)
    {
        if(hold_ms < KEY_LONG_MS)
        {
            hold_ms++;
        }
        if((0 == long_fired) && (hold_ms >= KEY_LONG_MS))
        {
            long_fired = 1;
            key_long_event = pressed_key;
        }
    }
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     取短按事件（读一次即清空）
*------------------------------------------------------------------------------------------------------------------*/
uint8 Key_Get_Event(void)
{
    uint8 event;

    interrupt_global_disable();
    event = key_short_event;
    key_short_event = KEY_NONE;
    interrupt_global_enable();

    return event;
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     取长按事件（读一次即清空）
*------------------------------------------------------------------------------------------------------------------*/
uint8 Key_Get_LongEvent(void)
{
    uint8 event;

    interrupt_global_disable();
    event = key_long_event;
    key_long_event = KEY_NONE;
    interrupt_global_enable();

    return event;
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     矩阵键盘 GPIO 初始化
*------------------------------------------------------------------------------------------------------------------*/
void My_Key_Init(void)
{
    gpio_init(KEY_ROW1, GPO, 1, GPO_OPEN_DRAIN);
    gpio_init(KEY_ROW2, GPO, 1, GPO_OPEN_DRAIN);
    gpio_init(KEY_COL1, GPI, 1, GPI_PULL_UP);
    gpio_init(KEY_COL2, GPI, 1, GPI_PULL_UP);
    gpio_init(KEY_COL3, GPI, 1, GPI_PULL_UP);
}
