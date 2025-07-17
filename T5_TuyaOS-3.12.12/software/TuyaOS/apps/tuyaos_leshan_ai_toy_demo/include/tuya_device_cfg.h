/**
 * @file tuya_device_cfg.h
 * @brief
 * @version 0.1
 * @date 2023-06-26
 *
 * @copyright Copyright (c) 2023 Tuya Inc. All Rights Reserved.
 *
 * Permission is hereby granted, to any person obtaining a copy of this software and
 * associated documentation files (the "Software"), Under the premise of complying
 * with the license of the third-party open source software contained in the software,
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software.
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 */

#ifndef __TUYA_DEVICE_CFG_H__
#define __TUYA_DEVICE_CFG_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "tuya_app_config.h"
#include "tuya_ai_toy.h"

#ifndef TY_SPK_DEFAULT_VOL
#define TY_SPK_DEFAULT_VOL 70
#endif

// default language type: 0: chinese, 1: english
#define TY_AI_DEFAULT_LANG 0

/**
 * @brief Firmware info
 *
 */
#define GFW_FIRMWARE_KEY_TY         "keytpvfk44w5qh7q"
#define GFW_FIRMWARE_KEY            "keyu7c8py4qkv5pk"

#define BM_T5AI_BOARD               1

#if defined(T5AI_BOARD) && T5AI_BOARD == 1
#define LCD_DEV_NAME     "ili9488"
#define LCD_WIDTH               320
#define LCD_HEIGHT              480
#define LCD_ROTATION            TKL_DISP_ROTATION_0
#define LCD_FPS                 10

#define BM_BT_POWER_EN         TUYA_GPIO_NUM_41
#define BM_T5_CAMERA_EN         TUYA_GPIO_NUM_28
#define BM_RK_POWER_EN          TUYA_GPIO_NUM_22
#define BM_WDOG_WDI_GPIO        TUYA_GPIO_NUM_26

#define BM_T5_KEY_PIN          TUYA_GPIO_NUM_23
#define BM_T5_POWER_PIN        TUYA_GPIO_NUM_18
#define LONE_PRESS_TIME         3000 // long press time, uint: ms

#define BM_WDOG_TIMEOUT         1000 * 1000
#define BM_WDOG_HL_INTERVAL     1
#define BM_WDOG_ENABLE          0
#define BM_CMD_VOICE_UP         "增大音量"
#define BM_CMD_VOICE_DOWN       "减小音量"
#define BM_CMD_VOICE_MAX        "最大音量"
#define BM_CMD_VOICE_MIN        "最小音量"
#define BM_CMD_VOICE_MIDDLE     "中等音量"
#define BM_CMD_OPEN_CAMERA      "开摄像头"
#define BM_CMD_CLOSE_CAMERA     "闭摄像头"
#define BM_CMD_SWITCH_MODE      "切换模式"


#if defined(BM_T5AI_BOARD) && BM_T5AI_BOARD == 1
#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = TUYA_GPIO_NUM_23, \
    .spk_en_pin = TUYA_GPIO_NUM_27, \
    .led_pin = TUYA_GPIO_NUM_8, \
    .trigger_mode = TY_AI_TRIGGER_MODE_HOLD, \
}
#else
#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = TUYA_GPIO_NUM_12, \
    .spk_en_pin = TUYA_GPIO_NUM_28, \
    .led_pin = TUYA_GPIO_NUM_1, \
    .trigger_mode = TY_AI_TRIGGER_MODE_HOLD, \
}
#endif
#elif  defined(T5AI_BOARD_EYES) && T5AI_BOARD_EYES == 1
#define LCD_DEV_NAME     "gc9a01"
#define LCD_WIDTH        240
#define LCD_HEIGHT       240
#define LCD_ROTATION     TKL_DISP_ROTATION_0
#define LCD_FPS          15

#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = TUYA_GPIO_NUM_12, \
    .spk_en_pin = TUYA_GPIO_NUM_27, \
    .led_pin = TUYA_GPIO_NUM_8, \
    .trigger_mode = TY_AI_TRIGGER_MODE_ONE_SHOT, \
}

#elif defined(T5AI_BOARD_EVB) && T5AI_BOARD_EVB == 1
#define LCD_DEV_NAME     "st7789"
#define LCD_WIDTH        240
#define LCD_HEIGHT       240
#define LCD_ROTATION     TKL_DISP_ROTATION_0
#define LCD_FPS          15

#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = TUYA_GPIO_NUM_4, \
    .spk_en_pin = TUYA_GPIO_NUM_19, \
    .led_pin = TUYA_GPIO_NUM_8, \
    .trigger_mode = TY_AI_TRIGGER_MODE_HOLD, \
}

#endif


#ifdef __cplusplus
}
#endif

#endif // __TUYA_DEVICE_CFG_H__
