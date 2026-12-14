#ifndef _BSP_KEY_H_
#define _BSP_KEY_H_

#include "zf_common_headfile.h"
#include "app_config.h"

#define KEY_NONE            0u      /* 无键 */
#define KEY_DEBOUNCE_MS     5u      /* 连续 5ms 读到同一键才承认（软件计数消抖，不用 delay） */
#define KEY_LONG_MS         800u    /* 按住超过 800ms 判为长按 */

/* 初始化 2x3 矩阵键盘（行开漏输出，列上拉输入） */
void My_Key_Init(void);

/* 按键扫描：必须在 1ms 定时器中断里调用，内部完成扫描、消抖、短按/长按判定 */
void Key_Tick(void);

/* 取短按事件：返回 1~6，0 表示没有；读一次即清空 */
uint8 Key_Get_Event(void);

/* 取长按事件：返回 1~6，0 表示没有；读一次即清空 */
uint8 Key_Get_LongEvent(void);

#endif
