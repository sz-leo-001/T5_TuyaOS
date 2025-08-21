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

typedef struct {
    AI_ATTR_BASE_T attr;
    CHAR_T scode[AI_SOLUTION_CODE_LEN];
    AI_INPUT_SEND_T biz_get[AI_BIZ_MAX_NUM];
    AI_OUTPUT_CBS_T output;
    BOOL_T codec_enable; // whether to enable codec to encode audio before upload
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
 * @brief ai agent deinit
 *
 */
VOID tuya_ai_agent_deinit(VOID);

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

/**
 * @brief ai agent create session
 *
 * @param[in] scode solution code
 *
 * @return OPRT_OK on success. Others on error, please refer to tuya_error_code.h
 */
OPERATE_RET tuya_ai_agent_crt_session(CHAR_T *scode);

/**
 * @brief ai agent del session
 *
 * @param[in] scode solution code
 *
 * @return OPRT_OK on success. Others on error, please refer to tuya_error_code.h
 */
OPERATE_RET tuya_ai_agent_del_session(CHAR_T *scode);

/**
 * @brief ai agent set solution code
 *
 * @param[in] scode solution code
 *
 */
VOID tuya_ai_agent_set_scode(CHAR_T *scode);

/**
 * @brief ai agent get event id
 *
 * @return event id
 */
AI_EVENT_ID tuya_ai_agent_get_eid(VOID);
#endif // __TUYA_AI_AGENT_H__