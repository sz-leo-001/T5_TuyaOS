/**
 * @file ai_demo_vad.h
 * @brief 
 * @version 0.1
 * @date 2025-04-23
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

#ifndef __AI_DEMO_VAD_H__
#define __AI_DEMO_VAD_H__

#include "tuya_cloud_types.h"

typedef enum {
    VAD_STATE_IDLE,
    VAD_STATE_START,
    VAD_STATE_ACTIVE,
    VAD_STATE_HOLDING,
    VAD_STATE_TIMEOUT,
    VAD_STATE_MAX
} VAD_STATE_E;

#define DEF_WAKUP_TIMEOUT_S 30 //s
#define DEF_VAD_END_THRESHOLD_MS 300 //ms
#define DEF_VAD_START_THRESHOLD_MS 300 //ms

typedef struct {
    UINT32_T wakeup_timeout_s;       // 唤醒后，VAD持续检测到静音/无声音的超时时间(s)，默认30s。超过30s后需要再次唤醒。
    UINT32_T vad_end_threshold_ms;   // 单次语音交互激活后的超时时间(ms)，默认500ms。表示一次会话结束。
    UINT32_T vad_start_threshold_ms; // 单次语音交互激活前的预处理时间(ms)，默认300ms。表示一次会话开始前的预缓冲时间。
} AI_DEMO_VAD_CFG_T;

OPERATE_RET ai_demo_vad_init(AI_DEMO_VAD_CFG_T *cfg);

OPERATE_RET ai_demo_vad_start(VOID);

OPERATE_RET ai_demo_vad_stop(VOID);

OPERATE_RET ai_demo_vad_write(UINT8_T *data, UINT_T len);

// interval use for active vad data
typedef VOID (*AI_VAD_PIPE_CB)(UINT8_T *data, UINT_T len);
VOID ai_demo_vad_set_pipe(AI_VAD_PIPE_CB pipe);

typedef VOID (*AI_VAD_STATE_CB)(VAD_STATE_E state);
VOID ai_demo_vad_set_state_cb(AI_VAD_STATE_CB cb);

#endif // __AI_DEMO_VAD_H__
