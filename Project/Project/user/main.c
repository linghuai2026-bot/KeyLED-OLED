/*********************************************************************************************************************
* 文件名称          main.c
* 功能说明          主程序：初始化 + 1ms 定时任务 + 主循环事件处理
*                   1) 1ms 定时器中断里做按键扫描（含消抖、长短按判定）、灯位置推进、呼吸灯调光
*                   2) 主循环只处理"事件"：取按键事件改模式，刷新 LED 与 OLED，定时打印串口
********************************************************************************************************************/
#include "zf_common_headfile.h"
#include "app_config.h"

/* 系统毫秒计数，供主循环做非阻塞定时（串口打印节拍） */
volatile uint32 g_ms_tick = 0;

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     1ms 定时器中断任务
* 说明         函数指针 tim0_irq_handler 指向本函数，由 TM0_IRQHandler 每 1ms 调用
*------------------------------------------------------------------------------------------------------------------*/
void My_Timer_Task(void)
{
    static uint16 run_delay_cnt = 0;                       /* 跑马灯节拍计数 */
    static uint16 flash_cnt     = 0;                       /* 闪烁半周期计数 */
    uint16 target_delay = 500;                             /* 中速 500ms 走一格 */

    g_ms_tick++;

    /* 按键扫描放在定时器中断里，禁止 delay 消抖 */
    Key_Tick();

    /* 按键状态显示 3s 倒计时，到点恢复显示 0 */
    if(display_timer > 0)
    {
        display_timer--;
        if(0 == display_timer)
        {
            last_key = 0;
        }
    }

    /* 三档速度：低速 800ms/格，中速 500ms/格，高速 200ms/格 */
    switch(current_speed)
    {
        case SPEED_LOW:     target_delay = 800; break;
        case SPEED_HIGH:    target_delay = 200; break;
        default:            target_delay = 500; break;
    }

    if(MODE_FLASH == current_mode)
    {
        /* 附加题：8 灯整体亮灭，500ms 翻转一次相位 */
        flash_cnt++;
        if(flash_cnt >= 500)
        {
            flash_cnt = 0;
            flash_on  = (uint8)(0 == flash_on);
        }
    }
    else if(MODE_HOLD == current_mode)
    {
        /* 附加题：停在当前位置，灯位置不推进 */
    }
    else
    {
        /* 跑马灯 / 奇偶灯：按节拍推进灯位置 */
        run_delay_cnt++;
        if(run_delay_cnt >= target_delay)
        {
            run_delay_cnt = 0;
            if(MODE_REVERSE == current_mode)
            {
                if(0 == run_index) { run_index = 7; }
                else               { run_index--; }
            }
            else
            {
                run_index++;
                if(run_index >= 8) { run_index = 0; }
            }
        }
    }

    /* 呼吸灯：占空比 0~10000 来回扫，每 ms 变 50，约 0.2s 到顶 */
    if(MODE_BREATH == current_mode)
    {
        if(pwm_dir > 0)
        {
            pwm_duty += 50;
            if(pwm_duty >= 10000)
            {
                pwm_duty = 10000;
                pwm_dir  = -1;
            }
        }
        else
        {
            if(pwm_duty >= 50) { pwm_duty -= 50; }
            else               { pwm_duty = 0; }
            if(0 == pwm_duty)
            {
                pwm_dir = 1;
            }
        }
    }
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     主函数
*------------------------------------------------------------------------------------------------------------------*/
void main(void)
{
    uint8  key_num;                 /* 短按事件 */
    uint8  long_num;                /* 长按事件 */
    uint8  shown_key;               /* 当前应显示的按键状态 */
    uint8  oled_mode  = 0xFF;       /* OLED 上次显示的内容，用于变化才刷新 */
    uint8  oled_speed = 0xFF;
    uint8  oled_key   = 0xFF;
    uint32 print_tick = 0;          /* 串口打印节拍 */
    uint32 now_tick;                /* 当前毫秒计数的快照 */

    clock_init(SYSTEM_CLOCK_30M);
    debug_init();                   /* 串口调试口 UART1，115200 */

    My_Key_Init();
    My_LED_Init();
    My_OLED_Init();

    pit_ms_init(TIM0_PIT, 1);       /* TIM0 1ms 周期中断 */
    tim0_irq_handler = My_Timer_Task;

    LED_Control(current_mode);
    if(OLED_Refresh(current_mode, current_speed, last_key))
    {
        oled_mode  = (uint8)current_mode;
        oled_speed = (uint8)current_speed;
        oled_key   = last_key;
    }
    printf("STC32G exam start\r\n");

    while(1)
    {
        key_num  = Key_Get_Event();
        long_num = Key_Get_LongEvent();

        if(0 != long_num)
        {
            /* 附加题：长按优先，且松开时不会再触发短按功能，与基础题互不冲突 */
            last_key      = long_num;
            display_timer = 3000;

            if(1 == long_num)                       /* key1 长按：8 灯交替闪烁 */
            {
                current_mode = MODE_FLASH;
                flash_on     = 1;
            }
            else if(2 == long_num)                  /* key2 长按：灯停在当前位置 */
            {
                current_mode = MODE_HOLD;
            }
        }
        else if(0 != key_num)
        {
            last_key      = key_num;
            display_timer = 3000;

            switch(key_num)
            {
                case 1: current_mode = MODE_FORWARD; break;
                case 2: current_mode = MODE_REVERSE; break;
                case 3: current_mode = MODE_ODD;     break;
                case 4: current_mode = MODE_EVEN;    break;
                case 5:                              /* 三档速度循环：中 -> 低 -> 高 -> 中 */
                {
                    if(SPEED_MID == current_speed)       { current_speed = SPEED_LOW; }
                    else if(SPEED_LOW == current_speed)  { current_speed = SPEED_HIGH; }
                    else                                 { current_speed = SPEED_MID; }
                    break;
                }
                case 6: current_mode = MODE_BREATH;  break;
                default: break;
            }
        }

        LED_Control(current_mode);

        /* 健康时只补发 0xAF；真正恢复成功才清空缓存强制重画 */
        if(OLED_Watchdog())
        {
            oled_mode  = 0xFF;
            oled_speed = 0xFF;
            oled_key   = 0xFF;
        }

        /* 内容变化才刷屏；只有刷成功才更新缓存，失败下一圈继续重试 */
        shown_key = (display_timer > 0) ? last_key : 0;
        if((shown_key != oled_key) || ((uint8)current_mode != oled_mode) || ((uint8)current_speed != oled_speed))
        {
            if(OLED_Refresh(current_mode, current_speed, shown_key))
            {
                oled_key   = shown_key;
                oled_mode  = (uint8)current_mode;
                oled_speed = (uint8)current_speed;
            }
        }

        /* 每 500ms 串口打印一次当前状态，便于现场演示串口通信 */
        /* 32 位计数读取时短暂关中断，避免读到一半被中断改写 */
        interrupt_global_disable();
        now_tick = g_ms_tick;
        interrupt_global_enable();

        if((uint32)(now_tick - print_tick) >= 500u)
        {
            print_tick = now_tick;
            printf("mode=%s speed=%s key=%d\r\n",
                   Mode_Name(current_mode), Speed_Name(current_speed), (uint16)last_key);
        }
    }
}
