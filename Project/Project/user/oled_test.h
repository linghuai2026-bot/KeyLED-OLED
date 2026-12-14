#ifndef OLED_TEST_H
#define OLED_TEST_H

#include "zf_common_typedef.h"

void OLED_Init(void);            /* 上电初始化（稍长 settle） */
void OLED_RecoverInit(void);     /* 运行中快速恢复（短 settle，避免主循环假死） */
uint8 OLED_IsReady(void);
uint8 OLED_DisplayOn(void);      /* 补发 0xAF；1=成功，0=失败且已标掉线 */

void OLED_Clear(void);
void OLED_ShowChar(uint8 column, uint8 row, uint8 character);
void OLED_ShowString(uint8 column, uint8 row, char *text);
void OLED_ShowNumber(uint8 column, uint8 row, uint16 number);

#endif
