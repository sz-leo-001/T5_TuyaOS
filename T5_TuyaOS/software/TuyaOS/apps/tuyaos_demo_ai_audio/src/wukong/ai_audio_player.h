/**
 * @file ai_audio_player.h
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

#ifndef __AI_AUDIO_PLAYER_H__
#define __AI_AUDIO_PLAYER_H__

#include "tuya_cloud_types.h"

typedef enum {
    ALART_TYPE_POWER_ON,             /* 开机上电播报 */
    ALART_TYPE_NOT_ACTIVE,           /* 还未配网 请先配网 */
    ALART_TYPE_NETWORK_CFG,          /* 进入配网状态，开始配网 */
    ALART_TYPE_NETWORK_CONNECTED,    /* 联网成功 */
    ALART_TYPE_NETWORK_FAIL,         /* 联网失败 重试 */
    ALART_TYPE_NETWORK_DISCONNECT,   /* 掉网 */
    ALART_TYPE_BATTERY_LOW,          /* 电量不足 */
    ALART_TYPE_PLEASE_AGAIN,         /* 请再说一遍 */
    ALART_TYPE_LONG_KEY_TALK,        /* 长按键对话 */
    ALART_TYPE_KEY_TALK,             /* 按键对话 */
    ALART_TYPE_WAKEUP_TALK,          /* 唤醒对话 */
    ALART_TYPE_RANDOM_TALK,          /* 任意对话 */
    ALART_TYPE_WAKEUP,               /* 唤醒应答 */
    ALART_TYPE_MAX,
} ALERT_TYPE_E;

typedef struct {
    UINT32_T rsvd;
} AUDIO_PLAYER_CFG_T;

OPERATE_RET ai_audio_player_init(AUDIO_PLAYER_CFG_T *cfg);

OPERATE_RET ai_audio_player_start(VOID);

OPERATE_RET ai_audio_player_stop(BOOL_T force);

OPERATE_RET ai_audio_player_write(UINT8_T *data, UINT_T len);

OPERATE_RET ai_audio_player_set_volume(UINT_T volume);

OPERATE_RET ai_audio_player_alert(ALERT_TYPE_E type);

BOOL_T ai_audio_player_is_playing(VOID);

#endif // __AI_AUDIO_PLAYER_H__
