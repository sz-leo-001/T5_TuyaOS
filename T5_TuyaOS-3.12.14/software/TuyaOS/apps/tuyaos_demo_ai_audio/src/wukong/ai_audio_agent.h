/**
 * @file ai_audio_agent.h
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

#ifndef __AI_AUDIO_AGENT_H__
#define __AI_AUDIO_AGENT_H__

#include "ty_cJSON.h"
#include "tuya_cloud_types.h"
#include "tuya_ai_client.h"

#define TY_BIZCODE_AI_CHAT      0x00010001

typedef struct {
    UINT32_T biz_code;
    VOID (*ai_audio_cb)(AI_STREAM_TYPE type, UINT8_T *data, UINT_T len);
    VOID (*ai_video_cb)(AI_STREAM_TYPE type, UINT8_T *data, UINT_T len);
    VOID (*ai_image_cb)(AI_STREAM_TYPE type, UINT8_T *data, UINT_T len);
    VOID (*ai_text_cb)(ty_cJSON *root);
} AI_AGENT_CFG_T;

OPERATE_RET ai_audio_agent_init(AI_AGENT_CFG_T *cfg);

// payload_type is only required when type is AI_EVENT_PAYLOADS_END
OPERATE_RET ai_audio_agent_upload_ctrl(AI_EVENT_TYPE type, AI_PACKET_PT payload_type);

OPERATE_RET ai_audio_agent_upload_stream(AI_PACKET_PT payload_type, AI_STREAM_TYPE stream_type, CHAR_T *data, UINT_T len);

BOOL_T ai_audio_agent_is_ready(VOID);

#endif // __AI_AUDIO_AGENT_H__
