/**
 * @file ai_audio_input.h
 * @brief 
 * @version 0.1
 * @date 2025-03-21
 * 
 * @copyright Copyright (c) 2025 Tuya Inc. All Rights Reserved.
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

#ifndef __AI_AUDIO_INPUT_H__
#define __AI_AUDIO_INPUT_H__

#include "tuya_cloud_types.h"

typedef enum {
    AI_TRIGGER_MODE_HOLD,       /** 按键对话 */
    AI_TRIGGER_MODE_ONE_SHOT,   /** 按键唤醒-回合对话 */
    AI_TRIGGER_MODE_WAKEUP,     /** 语音唤醒-回合对话 */
    AI_TRIGGER_MODE_FREE        /** 随意对话（需要先按键唤醒或者语音唤醒） */
} AI_TRIGGER_MODE_E;

typedef struct {
    AI_TRIGGER_MODE_E ai_trigger_mode;
    TUYA_GPIO_NUM_E ai_trigger_pin; // trigger pin for mode 0/1
    UINT_T ai_trigger_timeout; // 单位：s，除AI_TRIGGER_MODE_HOLD外，均需设置，默认30s
    TUYA_GPIO_NUM_E spk_en_pin; // T5 only
} AUDIO_INPUT_CFG_T;

OPERATE_RET ai_audio_input_init(AUDIO_INPUT_CFG_T *cfg);

AI_TRIGGER_MODE_E ai_audio_input_get_trigger_mode(VOID);

#endif // __AI_AUDIO_INPUT_H__
