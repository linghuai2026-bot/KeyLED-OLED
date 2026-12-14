#ifndef _BSP_LED_H_
#define _BSP_LED_H_

#include "zf_common_headfile.h"
#include "app_config.h"

/* 8 路普通 GPIO LED 的引脚表，定义在 bsp_led.c */
extern gpio_pin_enum led_pins[8];

/* 全局运行状态，定义在 bsp_led.c */
extern run_mode_t   current_mode;
extern speed_mode_t current_speed;
extern uint8        run_index;      /* 当前灯位置 0~7 */
extern uint16       pwm_duty;       /* 呼吸灯占空比 0~10000 */
extern int8         pwm_dir;        /* 呼吸灯方向：+1 变亮，-1 变暗 */
extern uint8        flash_on;       /* 附加题闪烁相位：1 全亮，0 全灭 */

void My_LED_Init(void);

/* 按当前模式刷新 LED 与 PWM 输出 */
void LED_Control(run_mode_t mode);

#endif
