#ifndef _APP_CONFIG_H_
#define _APP_CONFIG_H_

#include "zf_common_headfile.h"

/* 运行模式 */
typedef enum {
    MODE_NONE = 0,
    MODE_FORWARD,       /* key1 短按：正向跑马灯 */
    MODE_REVERSE,       /* key2 短按：反向跑马灯 */
    MODE_ODD,           /* key3：奇数灯依次点亮 */
    MODE_EVEN,          /* key4：偶数灯依次点亮 */
    MODE_BREATH,        /* key6：PWM 呼吸灯 */
    MODE_FLASH,         /* 附加题 key1 长按：8 灯整体亮灭交替闪烁 */
    MODE_HOLD           /* 附加题 key2 长按：灯停在当前位置不动 */
} run_mode_t;

/* 速度档位 */
typedef enum {
    SPEED_MID = 0,
    SPEED_LOW,
    SPEED_HIGH
} speed_mode_t;

/* 各功能模块的对外接口 */
#include "bsp_led.h"
#include "bsp_key.h"
#include "bsp_oled.h"

#endif
