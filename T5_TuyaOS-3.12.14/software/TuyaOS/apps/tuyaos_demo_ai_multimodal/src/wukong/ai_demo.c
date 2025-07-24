/**
 * @file ai_demo.c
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

#include "uni_log.h"
#include "base_event.h"
#include "tuya_svc_devos.h"
#include "ai_demo_vad.h"
#include "ai_demo_input.h"
#include "ai_demo_player.h"
#include "tuya_ai_agent.h"
#include "tuya_ai_output.h"
#include "./board/tkl_player.h"

/** recv event */
OPERATE_RET __ai_agent_event_cb(AI_EVENT_TYPE type, AI_PACKET_PT ptype)
{
    PR_DEBUG("===event type: %d", type);

    if(AI_EVENT_START == type) {
        tkl_player_start();

    } else if((AI_EVENT_END == type) || (AI_EVENT_CHAT_BREAK == type)) {
        tkl_player_stop();
    }

    return OPRT_OK;
}

/** recv media attr */
OPERATE_RET __ai_agent_media_attr_cb(AI_BIZ_ATTR_INFO_T *attr)
{
    PR_DEBUG("===media attr type: %d", attr->type);
    return OPRT_OK;
}

/** recv media data */
OPERATE_RET __ai_agent_media_data_cb(AI_PACKET_PT type, CHAR_T *data, UINT_T len, UINT_T total_len)
{
    OPERATE_RET rt = OPRT_OK;
    if(type == AI_PT_AUDIO) {
        rt = tkl_player_write_stream((UINT8_T *)data, len);
    } else if(type == AI_PT_VIDEO) {
    } else if(type == AI_PT_IMAGE) {
    } else if(type == AI_PT_FILE) {
    }
    return rt;
}

/** recv text stream */
OPERATE_RET __ai_agent_text_cb(AI_TEXT_TYPE_E type, ty_cJSON *root, BOOL_T eof)
{
    return OPRT_OK;
}

/** recv alert */
OPERATE_RET __ai_agent_alert_cb(AI_ALERT_TYPE_E type)
{
    PR_DEBUG("===alert type: %d", type);
    switch(type) {
        case AT_POWER_ON:
            ai_demo_player_alert(ALART_TYPE_POWER_ON);
            break;
        case AT_NOT_ACTIVE:
            ai_demo_player_alert(ALART_TYPE_NOT_ACTIVE);
            break;
        case AT_NETWORK_CFG:
            ai_demo_player_alert(ALART_TYPE_NETWORK_CFG);
            break;
        case AT_NETWORK_CONNECTED:
            ai_demo_player_alert(ALART_TYPE_NETWORK_CONNECTED);
            break;
        case AT_NETWORK_FAIL:
            ai_demo_player_alert(ALART_TYPE_NETWORK_FAIL);
            break;
        case AT_NETWORK_DISCONNECT:
            ai_demo_player_alert(ALART_TYPE_NETWORK_DISCONNECT);
            break;
        case AT_BATTERY_LOW:
            ai_demo_player_alert(ALART_TYPE_BATTERY_LOW);
            break;
        case AT_PLEASE_AGAIN:
            if((FALSE == tuya_ai_output_is_playing()) && (AI_TRIGGER_MODE_HOLD == ai_demo_input_get_trigger_mode())) {
                ai_demo_player_alert(ALART_TYPE_PLEASE_AGAIN);
            }
            break;
        default:
            break;
    }

    return OPRT_OK;
}

STATIC OPERATE_RET __ai_agent_init(VOID)
{
    OPERATE_RET rt = OPRT_OK;
    AI_AGENT_CFG_T ai_agent_cfg = {0};

    ai_agent_cfg.attr.audio.codec_type = AUDIO_CODEC_OPUS;
    ai_agent_cfg.attr.audio.sample_rate = 16000;
    ai_agent_cfg.attr.audio.channels = AUDIO_CHANNELS_MONO;
    ai_agent_cfg.attr.audio.bit_depth = 16;

    ai_agent_cfg.attr.video.codec_type = VIDEO_CODEC_H264;
    ai_agent_cfg.attr.video.sample_rate = 90000;
    ai_agent_cfg.attr.video.fps = 30;
    ai_agent_cfg.attr.video.width = 480;
    ai_agent_cfg.attr.video.height = 480;

    ai_agent_cfg.attr.image.format = IMAGE_FORMAT_JPEG;
    ai_agent_cfg.attr.image.width = 480;
    ai_agent_cfg.attr.image.height = 480;

    ai_agent_cfg.attr.file.format = FILE_FORMAT_MP4;
    memcpy(ai_agent_cfg.attr.file.file_name, "test.mp4", strlen("test.mp4"));

    ai_agent_cfg.output.alert_cb = __ai_agent_alert_cb;
    ai_agent_cfg.output.text_cb = __ai_agent_text_cb;
    ai_agent_cfg.output.media_data_cb = __ai_agent_media_data_cb;
    ai_agent_cfg.output.media_attr_cb = __ai_agent_media_attr_cb;
    ai_agent_cfg.output.event_cb = __ai_agent_event_cb;

    ai_agent_cfg.codec_enable = (AUDIO_CODEC_OPUS == ai_agent_cfg.attr.audio.codec_type);
    TUYA_CALL_ERR_RETURN(tuya_ai_agent_init(&ai_agent_cfg));
    return rt;
}

OPERATE_RET ai_demo_init(VOID_T)
{
    OPERATE_RET rt = OPRT_OK;

    AI_DEMO_INPUT_CFG_T ai_input_cfg = {
        .ai_trigger_mode = AI_TRIGGER_MODE_HOLD,
        .ai_trigger_pin = TUYA_GPIO_NUM_12,
        .spk_en_pin = TUYA_GPIO_NUM_28
    };
    AI_DEMO_PLAYER_CFG_T ai_player_cfg = {
        .rsvd = 0,
    };
    AI_DEMO_VAD_CFG_T ai_vad_cfg = {
        .wakeup_timeout_s = DEF_WAKUP_TIMEOUT_S,
        .vad_end_threshold_ms = DEF_VAD_END_THRESHOLD_MS,
        .vad_start_threshold_ms = DEF_VAD_START_THRESHOLD_MS
    };

    TUYA_CALL_ERR_RETURN(__ai_agent_init());
    TUYA_CALL_ERR_RETURN(ai_demo_vad_init(&ai_vad_cfg));
    TUYA_CALL_ERR_RETURN(ai_demo_input_init(&ai_input_cfg));
    TUYA_CALL_ERR_RETURN(ai_demo_player_init(&ai_player_cfg));

    return rt;
}
