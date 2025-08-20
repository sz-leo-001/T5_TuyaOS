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
#define TY_SPK_DEFAULT_VOL 100
#endif

// default language type: 0: chinese, 1: english
#define TY_AI_DEFAULT_LANG 0

// default chat mode
#define TY_AI_DEFAULT_CHAT_MODE TY_AI_TRIGGER_MODE_HOLD

// default lowpower mode, default is deepsleep, use audio trigger pin as wakeup pin 
// if dont need spport lowpower mode, remove this macro.
#define TY_AI_DEFAULT_LOWP_MODE TUYA_CPU_SLEEP

// enable ai monitor, default not support, the tool not ready now
#define ENABLE_APP_AI_MONITOR 0

// enable ai opus encode
#define ENABLE_APP_OPUS_ENCODER 1

// enable ai audio analysis
#define ENABLE_AUDIO_ANALYSIS 0

#define BM_RMS_VOLUME               1

/**
 * @brief Firmware info
 *
 */
#define GFW_FIRMWARE_KEY_TY "keyw3ajh4nytqpuk"
#define GFW_FIRMWARE_KEY "keyfqaeurftaekfg"

#if defined(T5AI_BM) && T5AI_BM == 1
#define LCD_DEV_NAME     "gc9a01"
#define LCD_WIDTH        128
#define LCD_HEIGHT       128
#define LCD_ROTATION     TKL_DISP_ROTATION_180
#define LCD_FPS          10

#define BM_VOICE_POWER_EN       TUYA_GPIO_NUM_47
#define BM_BT_POWER_EN          TUYA_GPIO_NUM_17
#define BM_T5_CAMERA_EN         TUYA_GPIO_NUM_28
#define BM_RK_POWER_EN          TUYA_GPIO_NUM_22

#define BM_T5_KEY_PIN           TUYA_GPIO_NUM_23
#define BM_TOUCH_CFG_PIN        TUYA_GPIO_NUM_19
#define BM_VOICE_TOUCH_CFG_PIN  TUYA_GPIO_NUM_42
#define APP_VOICE_UART          TUYA_UART_NUM_0

#define BM_T5_POWER_PIN         TUYA_GPIO_NUM_18
#define LONE_PRESS_TIME         3000 // long press time, uint: ms

#define BM_IMU_IRQ           TUYA_GPIO_NUM_25
#define BM_IMU_IIC_SCL       TUYA_GPIO_NUM_38
#define BM_IMU_IIC_SDA       TUYA_GPIO_NUM_39

#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = BM_T5_KEY_PIN, \
    .spk_en_pin = TUYA_GPIO_NUM_27, \
    .led_pin = TUYA_GPIO_NUM_8, \
    .trigger_mode = TY_AI_DEFAULT_CHAT_MODE, \
}

#elif defined(T5AI_BOARD) && T5AI_BOARD == 1
#define LCD_DEV_NAME     "ili9488"
#define LCD_WIDTH        320
#define LCD_HEIGHT       480
#define LCD_ROTATION     TKL_DISP_ROTATION_0
#define LCD_FPS          10

#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = TUYA_GPIO_NUM_12, \
    .spk_en_pin = TUYA_GPIO_NUM_28, \
    .led_pin = TUYA_GPIO_NUM_1, \
    .trigger_mode = TY_AI_DEFAULT_CHAT_MODE, \
}

#elif  defined(T5AI_BOARD_EYES) && T5AI_BOARD_EYES == 1
#define LCD_DEV_NAME     "st7735s"
#define LCD_WIDTH        128
#define LCD_HEIGHT       128
#define LCD_ROTATION     TKL_DISP_ROTATION_180
#define LCD_FPS          10

#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = TUYA_GPIO_NUM_12, \
    .spk_en_pin = TUYA_GPIO_NUM_28, \
    .led_pin = TUYA_GPIO_NUM_1, \
    .trigger_mode = TY_AI_DEFAULT_CHAT_MODE, \
}

#elif defined(T5AI_BOARD_EVB) && T5AI_BOARD_EVB == 1
#define TUYA_AI_TOY_BATTERY_ENABLE 1
#define LCD_DEV_NAME     "st7789"
#define LCD_WIDTH        240
#define LCD_HEIGHT       240
#define LCD_ROTATION     TKL_DISP_ROTATION_0
#define LCD_FPS          15

#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = TUYA_GPIO_NUM_4, \
    .spk_en_pin = TUYA_GPIO_NUM_19, \
    .led_pin = TUYA_GPIO_NUM_8, \
    .trigger_mode = TY_AI_DEFAULT_CHAT_MODE, \
}

#elif defined(T5AI_BOARD_ROBOT) && T5AI_BOARD_ROBOT == 1
#define LCD_DEV_NAME     "st7789p3"
#define LCD_WIDTH        320
#define LCD_HEIGHT       172
#define LCD_ROTATION     TKL_DISP_ROTATION_0
#define LCD_FPS          10

#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = TUYA_GPIO_NUM_12, \
    .spk_en_pin = TUYA_GPIO_NUM_28, \
    .led_pin = TUYA_GPIO_NUM_1, \
    .trigger_mode = TY_AI_DEFAULT_CHAT_MODE, \
}

#elif defined(T5AI_BOARD_CELLULAR) && T5AI_BOARD_CELLULAR == 1
#define TUYA_AI_TOY_BATTERY_ENABLE 1
#define TY_AI_TOY_CFG_DEFAULT { \
    .audio_trigger_pin = TUYA_GPIO_NUM_47, \
    .spk_en_pin = TUYA_GPIO_NUM_45, \
    .led_pin = TUYA_GPIO_NUM_7, \
    .trigger_mode = TY_AI_DEFAULT_CHAT_MODE, \
}
#endif


#ifdef __cplusplus
}
#endif

#endif // __TUYA_DEVICE_CFG_H__
