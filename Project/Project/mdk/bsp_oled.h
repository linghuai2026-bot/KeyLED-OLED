#ifndef _BSP_OLED_H_
#define _BSP_OLED_H_

#include "zf_common_headfile.h"
#include "app_config.h"

/* 全局变量，定义在 bsp_oled.c */
extern uint8  last_key;         /* 最近一次触发的键值，0 表示无 */
extern uint16 display_timer;    /* 按键状态显示倒计时，单位 ms，3s 后归零 */

void My_OLED_Init(void);
/* OLED 掉线 / 被复位自恢复；返回 1 表示刚恢复、需要重画一次 */
uint8 OLED_Watchdog(void);


/* 刷新屏幕：第 1 行模式、第 2 行速度档位、第 3 行按键状态 */
void OLED_Refresh(run_mode_t mode, speed_mode_t speed, uint8 key);

/* 模式/档位的中文说明名，供 OLED 与串口打印共用 */
char *Mode_Name(run_mode_t mode);
char *Speed_Name(speed_mode_t speed);

#endif
