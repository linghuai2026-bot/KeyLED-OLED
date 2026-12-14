#ifndef OLED_TEST_H
#define OLED_TEST_H

#include "zf_common_typedef.h"

void OLED_Init(void);
uint8 OLED_IsReady(void);
void  OLED_DisplayOn(void);      /* 补发 0xAF：屏被复位后恢复显示 */

void OLED_Clear(void);
void OLED_ShowChar(uint8 column, uint8 row, uint8 character);
void OLED_ShowString(uint8 column, uint8 row, char *text);
void OLED_ShowNumber(uint8 column, uint8 row, uint16 number);

#endif
