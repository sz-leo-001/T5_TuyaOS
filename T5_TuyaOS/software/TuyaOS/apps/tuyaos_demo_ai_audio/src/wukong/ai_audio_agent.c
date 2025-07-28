/**
 * @file ai_audio_agent.c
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

#include <stdio.h>
#include "ai_audio_agent.h"
#include "ai_audio_input.h"
#include "ai_audio_player.h"
#include "uni_log.h"
#include "base_event.h"
#include "tuya_ai_biz.h"
#include "tuya_ai_client.h"
#include "tuya_ai_event.h"

typedef struct {
    AI_AGENT_CFG_T cfg;
    USHORT_T audio_channel_id;
    USHORT_T text_channel_id;
    USHORT_T video_channel_id;
    USHORT_T image_channel_id;
    CHAR_T sid[AI_UUID_V4_LEN + 1]; // session id
    CHAR_T eid[AI_UUID_V4_LEN + 1]; // event id
} AI_AGENT_CTX_T;

STATIC AI_AGENT_CTX_T ai_agent_ctx;

STATIC OPERATE_RET __ai_event_cb(AI_EVENT_TYPE type, AI_SESSION_ID sid, AI_EVENT_ID eid, BYTE_T *attr, UINT_T len)
{
    PR_DEBUG("[====ai event cb====] type:%d, sid:%s, eid:%d", type, sid, eid);

    return OPRT_OK;
}

OPERATE_RET __ai_text_recv_cb(AI_BIZ_ATTR_INFO_T *attr, AI_BIZ_HEAD_INFO_T *head, CHAR_T *data, VOID *usr_data)
{
    if(!data || !head || !head->len) {
        return OPRT_OK;
    }

    ty_cJSON *root = ty_cJSON_Parse(data);
    if (root == NULL) {
        PR_ERR("parse json failed: %s", data);
        return OPRT_COM_ERROR;
    }

    ty_cJSON *node = ty_cJSON_GetObjectItem(root, "bizType");
    CHAR_T *bizType = ty_cJSON_GetStringValue(node);

    node = ty_cJSON_GetObjectItem(root, "eof");
    BOOL_T eof = ty_cJSON_GetNumberValue(node);

    if (eof && strcmp(bizType, "ASR") == 0) {
        node = ty_cJSON_GetObjectItem(ty_cJSON_GetObjectItem(root, "data"), "text");
        if((strlen(ty_cJSON_GetStringValue(node)) == 0) && (ai_audio_input_get_trigger_mode() == AI_TRIGGER_MODE_HOLD)) {
            ai_audio_player_alert(ALART_TYPE_PLEASE_AGAIN);
        }
    } else if (strcmp(bizType, "NLG") == 0) {

    } else if (eof && strcmp(bizType, "SKILL") == 0) {

    }

    if(ai_agent_ctx.cfg.ai_text_cb) {
        ai_agent_ctx.cfg.ai_text_cb(root);
    }

    ty_cJSON_Delete(root);

    return OPRT_OK;
}

OPERATE_RET __ai_audio_recv_cb(AI_BIZ_ATTR_INFO_T *attr, AI_BIZ_HEAD_INFO_T *head, CHAR_T *data, VOID *usr_data)
{
    OPERATE_RET rt = OPRT_OK;

    if(ai_agent_ctx.cfg.ai_audio_cb) {
        ai_agent_ctx.cfg.ai_audio_cb(head->stream_flag, (UINT8_T *)data, head->len);
    } else {
        switch (head->stream_flag) {
            case AI_STREAM_START:
                if (attr && attr->flag == AI_HAS_ATTR && attr->type == AI_PT_AUDIO) {
                    PR_DEBUG("audo start. codec_type: %d, sample_rate:%d, channels:%d, bit_depth:%d",
                        attr->value.audio.base.codec_type, attr->value.audio.base.sample_rate,
                        attr->value.audio.base.channels, attr->value.audio.base.bit_depth);
                }
    
                rt = ai_audio_player_start();
                break;
            case AI_STREAM_ING:
                rt = ai_audio_player_write((UINT8_T *)data, head->len);
                break;
            case AI_STREAM_END:
                PR_DEBUG("audio end");
                rt = ai_audio_player_stop(FALSE);
                break;
            default:
                break;
        }
    }

    return rt;
}

STATIC OPERATE_RET _ai_session_new(VOID_T *data)
{
    PR_DEBUG("ai session new");

    OPERATE_RET rt = OPRT_OK;

    AI_SESSION_CFG_T session_cfg = {0};
    memset(&session_cfg, 0, SIZEOF(AI_SESSION_CFG_T));

    session_cfg.send_num = 4;
    session_cfg.send[0].id = tuya_ai_biz_get_send_id();
    session_cfg.send[0].type = AI_PT_AUDIO;
    session_cfg.send[1].id = tuya_ai_biz_get_send_id();
    session_cfg.send[1].type = AI_PT_VIDEO;
    session_cfg.send[2].id = tuya_ai_biz_get_send_id();
    session_cfg.send[2].type = AI_PT_TEXT;
    session_cfg.send[3].id = tuya_ai_biz_get_send_id();
    session_cfg.send[3].type = AI_PT_IMAGE;

    session_cfg.recv_num = 2;
    session_cfg.recv[0].id = tuya_ai_biz_get_recv_id();
    session_cfg.recv[0].cb = __ai_text_recv_cb;
    session_cfg.recv[1].id = tuya_ai_biz_get_recv_id();
    session_cfg.recv[1].cb = __ai_audio_recv_cb;

    session_cfg.event_cb = __ai_event_cb;

    // 支持的tts格式
    CHAR_T attr_tts_order[128] = {0};
    snprintf(attr_tts_order, 128, "{\"tts.order.supports\":[{\"format\":\"mp3\",\"container\":\"\",\"sampleRate\":16000,\"bitDepth\":\"16\",\"channels\":1}]}");

    AI_ATTRIBUTE_T attr[2] = {{
        .type = 1003,
        .payload_type = ATTR_PT_U8,
        .length = 1,
        .value.u8 = 2 // 2表示设备
    },{
        .type = 1004,
        .payload_type = ATTR_PT_STR,
        .length = strlen(attr_tts_order),
        .value.str = attr_tts_order, // tts.order.supports
    }};
    BYTE_T *out = NULL;
    UINT_T out_len = 0;
    tuya_pack_user_attrs(attr, CNTSOF(attr), &out, &out_len);

    rt = tuya_ai_biz_crt_session(ai_agent_ctx.cfg.biz_code, 0, &session_cfg, out, out_len, NULL, ai_agent_ctx.sid);
    if (rt != OPRT_OK) {
        PR_ERR("create session failed");
    } else {
        ai_agent_ctx.audio_channel_id = session_cfg.send[0].id;
        ai_agent_ctx.video_channel_id = session_cfg.send[1].id;
        ai_agent_ctx.text_channel_id = session_cfg.send[2].id;
        ai_agent_ctx.image_channel_id = session_cfg.send[3].id;
    }

    tal_free(out);

    return ai_audio_player_alert(ALART_TYPE_NETWORK_CONNECTED);
}

STATIC OPERATE_RET _ai_session_closed(VOID_T *data)
{
    PR_DEBUG("ai session closed");
    return ai_audio_player_alert(ALART_TYPE_NETWORK_DISCONNECT);
}

STATIC OPERATE_RET _ai_agent_init(VOID_T *data)
{
    PR_DEBUG("ai agent init");
    return tuya_ai_client_init(NULL);
}

OPERATE_RET ai_audio_agent_init(AI_AGENT_CFG_T *cfg)
{
    memcpy(&ai_agent_ctx.cfg, cfg, SIZEOF(AI_AGENT_CFG_T));

    ty_subscribe_event(EVENT_RUN,"ai.agent", _ai_agent_init, SUBSCRIBE_TYPE_ONETIME);
    ty_subscribe_event(EVENT_AI_SESSION_NEW,"ai.agent", _ai_session_new, SUBSCRIBE_TYPE_NORMAL);
    ty_subscribe_event(EVENT_AI_SESSION_CLOSE,"ai.agent", _ai_session_closed, SUBSCRIBE_TYPE_NORMAL);
    
    return OPRT_OK;
}

OPERATE_RET ai_audio_agent_upload_stream(AI_PACKET_PT payload_type, AI_STREAM_TYPE stream_type, CHAR_T *data, UINT_T len)
{
    PR_DEBUG("[upload stream] payload_type:%d, stream_type:%d, len:%d", payload_type, stream_type, len);

    USHORT_T channel_id = ai_agent_ctx.audio_channel_id;
    AI_BIZ_ATTR_INFO_T attr = {
        .flag = AI_HAS_ATTR,
        .type = payload_type,
        .value.audio = {
            .base.codec_type = AUDIO_CODEC_PCM,
            .base.sample_rate = 16000,
            .base.channels = AUDIO_CHANNELS_MONO,
            .base.bit_depth = 16,
            .option.user_len = 0,
            .option.user_data = NULL,
            .option.session_id_list = NULL,
        },
    };

    if(AI_PT_TEXT == payload_type) {
        attr.value.text.session_id_list = NULL;
        channel_id = ai_agent_ctx.text_channel_id;
    } else if(AI_PT_IMAGE == payload_type) {
        channel_id = ai_agent_ctx.image_channel_id;
    } else if(AI_PT_VIDEO == payload_type) {
        channel_id = ai_agent_ctx.video_channel_id;
    }

    AI_BIZ_HEAD_INFO_T head = {
        .value.audio = {
            .timestamp = tal_system_get_millisecond(),
            .pts = 0,
        },
        .len = len,
        .stream_flag = stream_type,
    };

    return tuya_ai_send_biz_pkt(channel_id, ((AI_STREAM_START == stream_type) ? &attr : NULL), payload_type, &head, data);
}

OPERATE_RET __ai_event_start(VOID)
{
    OPERATE_RET rt = OPRT_OK;
    memset(ai_agent_ctx.eid, 0, SIZEOF(ai_agent_ctx.eid));

    CHAR_T attr_asr_enable_vad[64] = {0};
    snprintf(attr_asr_enable_vad, sizeof(attr_asr_enable_vad), "{\"asr.enableVad\":true}");

    AI_ATTRIBUTE_T attr[] = {{
        .type = 1003,
        .payload_type = ATTR_PT_STR,
        .length = strlen(attr_asr_enable_vad),
        .value.str = attr_asr_enable_vad, // tts.order.supports
    }};

    BYTE_T *out = NULL;
    UINT_T out_len = 0;
    tuya_pack_user_attrs(attr, CNTSOF(attr), &out, &out_len);

    rt = tuya_ai_event_start(ai_agent_ctx.sid, ai_agent_ctx.eid, out, out_len);
    tal_free(out);
    return rt;
}

OPERATE_RET __ai_event_payloads_end(AI_PACKET_PT payload_type)
{
    OPERATE_RET rt = OPRT_OK;
    AI_ATTRIBUTE_T attr[] = {{
        .type = 1002,
        .payload_type = ATTR_PT_U16,
        .length = 2,
        .value.u16 = ai_agent_ctx.audio_channel_id,
    }};
    if(AI_PT_TEXT == payload_type) {
        attr[0].value.u16 = ai_agent_ctx.text_channel_id;
    } else if(AI_PT_IMAGE == payload_type) {
        attr[0].value.u16 = ai_agent_ctx.image_channel_id;
    } else if(AI_PT_VIDEO == payload_type) {
        attr[0].value.u16 = ai_agent_ctx.video_channel_id;
    }

    BYTE_T *out = NULL;
    UINT_T out_len = 0;
    tuya_pack_user_attrs(attr, CNTSOF(attr), &out, &out_len);

    rt = tuya_ai_event_payloads_end(ai_agent_ctx.sid, ai_agent_ctx.eid, out, out_len);
    tal_free(out);
    return rt;
}

OPERATE_RET ai_audio_agent_upload_ctrl(AI_EVENT_TYPE type, AI_PACKET_PT payload_type)
{
    OPERATE_RET rt = OPRT_OK;

    PR_DEBUG("[upload ctrl] type:%d", type);

    if(AI_EVENT_START == type) {
        rt = __ai_event_start();
    } else if(AI_EVENT_PAYLOADS_END == type) {
        rt = __ai_event_payloads_end(payload_type);
    } else if(AI_EVENT_END == type) {
        rt = tuya_ai_event_end(ai_agent_ctx.sid, ai_agent_ctx.eid, NULL, 0);
    } else if(AI_EVENT_ONE_SHOT == type) {
        rt = tuya_ai_event_one_shot(ai_agent_ctx.sid, ai_agent_ctx.eid, NULL, 0);
    } else if(AI_EVENT_CHAT_BREAK == type) {
        rt = tuya_ai_event_chat_break(ai_agent_ctx.sid, ai_agent_ctx.eid, NULL, 0);
    }

    return rt;
}

BOOL_T ai_audio_agent_is_ready(VOID)
{
    return tuya_ai_client_is_ready();
}
