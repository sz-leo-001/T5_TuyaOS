/**
 * @file tuya_ai_agent.h
 * @brief
 * @version 0.1
 * @date 2025-04-17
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

#ifndef __TUYA_AI_AGENT_H__
#define __TUYA_AI_AGENT_H__

#include "tuya_cloud_types.h"
#include "tuya_ai_client.h"
#include "tuya_ai_biz.h"
#include "tuya_ai_event.h"
#include "tuya_ai_input.h"
#include "tuya_ai_output.h"

typedef union {
    /** video attr */
    AI_VIDEO_ATTR_BASE_T video;
    /** audio attr */
    AI_AUDIO_ATTR_BASE_T audio;
    /** image attr */
    AI_IMAGE_ATTR_BASE_T image;
    /** file attr */
    AI_FILE_ATTR_BASE_T file;
} AI_ATTR_BIZ_T;

typedef enum {
    /*audio input - llm handle - audio output*/
    AI_WF_ASR_LLM_TTS,
    /*audio input - llm handle - text output*/
    AI_WF_ASR_LLM,
    /*audio input - text output*/
    AI_WF_ASR,
    /*text input - llm handle - text output*/
    AI_WF_LLM,
    /*text input - llm handle - audio output*/
    AI_WF_LLM_TTS
} AI_WORK_FLOW_E;
typedef struct {
    AI_ATTR_BASE_T attr;
    AI_WORK_FLOW_E work_flow;
    AI_INPUT_SEND_T biz_get[AI_MAX_SESSION_ID_NUM];
    AI_OUTPUT_CBS_T output;
} AI_AGENT_CFG_T;

/**
 * @brief ai agent init
 *
 * @param[in] cfg agent cfg
 *
 * @return OPRT_OK on success. Others on error, please refer to tuya_error_code.h
 */
OPERATE_RET tuya_ai_agent_init(AI_AGENT_CFG_T *cfg);

/**
 * @brief ai agent event
 *
 * @param[in] etype event type
 * @param[in] ptype packet type
 *
 * @return OPRT_OK on success. Others on error, please refer to tuya_error_code.h
 */
OPERATE_RET tuya_ai_agent_event(AI_EVENT_TYPE etype, AI_PACKET_PT ptype);

/**
 * @brief ai agent set attribute
 *
 * @param[in] ptype packet type
 * @param[in] attr attribute
 *
 * @return OPRT_OK on success. Others on error, please refer to tuya_error_code.h
 */
VOID tuya_ai_agent_set_attr(AI_PACKET_PT ptype, AI_ATTR_BIZ_T *attr);
#endif // __TUYA_AI_AGENT_H__
