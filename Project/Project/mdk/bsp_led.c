/*********************************************************************************************************************
* 文件名称          bsp_led.c
* 功能说明          8 路 LED + 1 路 PWM 呼吸灯
*                   全部为低电平点亮；LED1(P1.0) 由 PWMA_CH1P_P10 输出 PWM
********************************************************************************************************************/
#include "zf_common_headfile.h"
#include "app_config.h"

/* LED2~LED9 在题目表格里给出的引脚顺序 */
gpio_pin_enum led_pins[8] = {IO_P03, IO_P02, IO_P01, IO_P45, IO_P27, IO_P26, IO_P23, IO_P22};

/* 全局运行状态 */
run_mode_t   current_mode  = MODE_NONE;
speed_mode_t current_speed = SPEED_MID;
uint8        run_index     = 0;
uint16       pwm_duty      = 0;
int8         pwm_dir       = 1;
uint8        flash_on      = 0;

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     LED 与 PWM 初始化
*------------------------------------------------------------------------------------------------------------------*/
void My_LED_Init(void)
{
    uint8 i;

    for(i = 0; i < 8; i++)
    {
        gpio_init(led_pins[i], GPO, 1, GPO_PUSH_PULL);   /* 初始输出高 = 全灭 */
    }

    pwm_init(PWMA_CH1P_P10, 1000, 0);                    /* 1kHz，占空比范围 0~10000 */
}

/*-------------------------------------------------------------------------------------------------------------------
* 函数简介     根据模式刷新 LED
* 参数         mode 当前运行模式
* 说明         先全部熄灭，再按模式点亮，避免上一种模式的残留
*------------------------------------------------------------------------------------------------------------------*/
void LED_Control(run_mode_t mode)
{
    uint8 i;

    for(i = 0; i < 8; i++)
    {
        gpio_set_level(led_pins[i], 1);
    }

    if(MODE_BREATH != mode)
    {
        pwm_set_duty(PWMA_CH1P_P10, 0);                  /* 非呼吸灯模式关掉 PWM，防止 L1 半亮 */
    }

    switch(mode)
    {
        case MODE_FORWARD:
        case MODE_REVERSE:
        case MODE_HOLD:                                  /* 附加题：停在当前位置，只亮当前这一颗 */
        {
            gpio_set_level(led_pins[run_index], 0);
            break;
        }

        case MODE_ODD:                                   /* 0,2,4,6 即 LED1/3/5/7 */
        {
            if(0 == (run_index & 0x01))
            {
                gpio_set_level(led_pins[run_index], 0);
            }
            break;
        }

        case MODE_EVEN:                                  /* 1,3,5,7 即 LED2/4/6/8 */
        {
            if(0 != (run_index & 0x01))
            {
                gpio_set_level(led_pins[run_index], 0);
            }
            break;
        }

        case MODE_FLASH:                                 /* 附加题：8 灯整体亮灭交替闪烁 */
        {
            if(0 != flash_on)
            {
                for(i = 0; i < 8; i++)
                {
                    gpio_set_level(led_pins[i], 0);
                }
            }
            break;
        }

        case MODE_BREATH:
        {
            pwm_set_duty(PWMA_CH1P_P10, pwm_duty);
            break;
        }

        default:
        {
            break;
        }
    }
}
