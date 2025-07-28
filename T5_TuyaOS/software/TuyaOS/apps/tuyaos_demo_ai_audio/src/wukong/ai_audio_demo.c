/**
 * @file ai_audio_demo.c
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
#include "ai_audio_agent.h"
#include "ai_audio_input.h"
#include "ai_audio_player.h"

STATIC OPERATE_RET  __devos_state_evt(VOID *data)
{
    DEVOS_STATE_E state = (DEVOS_STATE_E)data;

    if (state == DEVOS_STATE_UNREGISTERED) {
        ai_audio_player_alert(ALART_TYPE_NETWORK_CFG);
    }

    return OPRT_OK;
}

// {
//     "duration": 100,
//     "albumName": "测试专辑",
//     "artist": "周杰伦",
//     "trackName": "玫瑰花的葬礼",
//     "trackTags": [
//         "音乐",
//         "music",
//         "song",
//         "歌曲",
//         "mp3",
//         "许嵩"
//     ],
//     "class": "com.tuya.polysense.client.demo.response.TrackInfoResp",
//     "albumCoverURL": "http://imgopen.xmcdn.com/group64/M02/08/94/wKgMc11L8M2SQ1wCAAbffih2dAI698.jpg!op_type=5&upload_type=album&device_type=ios&name=medium&magick=png",
//     "playURL": "https://ice-public-1254153901.cos.ap-shanghai.myqcloud.com/test/m4/许嵩-玫瑰花的葬礼.mp3"
// }
STATIC VOID __ai_agent_parse_playlist(ty_cJSON *playItem)
{
    ty_cJSON *duration = ty_cJSON_GetObjectItem(playItem, "duration");
    ty_cJSON *albumName = ty_cJSON_GetObjectItem(playItem, "albumName");
    ty_cJSON *artist = ty_cJSON_GetObjectItem(playItem, "artist");
    ty_cJSON *trackName = ty_cJSON_GetObjectItem(playItem, "trackName");
    ty_cJSON *trackTags = ty_cJSON_GetObjectItem(playItem, "trackTags");
    ty_cJSON *class = ty_cJSON_GetObjectItem(playItem, "class");
    ty_cJSON *albumCoverURL = ty_cJSON_GetObjectItem(playItem, "albumCoverURL");
    ty_cJSON *playURL = ty_cJSON_GetObjectItem(playItem, "playURL");
    // TODO
}

// {"bizId":"asr-1741763201372","bizType":"ASR","eof":1,"data":{"text":"这是ASR文本！"}}
// {"bizId":"nlg-1741763173046","bizType":"NLG","eof":0,"data":{"content":"这是NLG响应文本！","appendMode":"append","finish":false}}
// {"bizId":"skill-........emo","bizType":"SKILL","eof":1,"data":{"code":"emo","skillContent":{"emotion": ["sad", "happy"], "text":["😢","😀"]}}}
// {"bizId":"skill-......music","bizType":"SKILL","eof":1,"data":{"code":"music","skillContent":{"playList": [item1, item2]}}}
STATIC VOID __ai_agent_txt_cb(ty_cJSON *root)
{
    INT_T i = 0;
    ty_cJSON *bizType = ty_cJSON_GetObjectItem(root, "bizType");
    ty_cJSON *eof = ty_cJSON_GetObjectItem(root, "eof");
    ty_cJSON *data = ty_cJSON_GetObjectItem(root, "data");

    if (eof->valueint && (strcmp(bizType->valuestring, "ASR") == 0)) {
        ty_cJSON *text = ty_cJSON_GetObjectItem(data, "text");
        PR_DEBUG("ASR text: %s", text->valuestring);
        // TODO
    } else if (strcmp(bizType->valuestring, "NLG") == 0) {
        ty_cJSON *content = ty_cJSON_GetObjectItem(data, "content");
        PR_DEBUG("NLG text: %s", content->valuestring);
        // TODO
    } else if (eof->valueint && strcmp(bizType->valuestring, "SKILL") == 0) {
        ty_cJSON *code = ty_cJSON_GetObjectItem(data, "code");
        ty_cJSON *skillContent = ty_cJSON_GetObjectItem(data, "skillContent");
        PR_DEBUG("skill code: %s", code->valuestring);
        if(skillContent->valuestring) PR_DEBUG("skill content: %s", skillContent->valuestring);

        // TODO
        if(strcmp(code->valuestring, "emo") == 0) {
            ty_cJSON *emotion = ty_cJSON_GetObjectItem(skillContent, "emotion");
            ty_cJSON *text = ty_cJSON_GetObjectItem(skillContent, "text");
            for(i = 0; i < ty_cJSON_GetArraySize(emotion); i++) {
                if(ty_cJSON_GetArrayItem(emotion, i)->valuestring) PR_DEBUG("emotion: %s", ty_cJSON_GetArrayItem(emotion, i)->valuestring);
                if(ty_cJSON_GetArrayItem(text, i)->valuestring) PR_DEBUG("text:%s", ty_cJSON_GetArrayItem(text, i)->valuestring);
            }
        } else if(strcmp(code->valuestring, "music") == 0) {
            ty_cJSON *playList = ty_cJSON_GetObjectItem(skillContent, "playList");
            for(i = 0; i < ty_cJSON_GetArraySize(playList); i++) {
                __ai_agent_parse_playlist(ty_cJSON_GetArrayItem(playList, i));
            }
        }
    }
}

STATIC VOID __ai_agent_audio_cb(AI_STREAM_TYPE type, UINT8_T *data, UINT_T len)
{
    if (type == AI_STREAM_START) {
        // start
    } else if (type == AI_STREAM_ING) {
        // data and len
    } else if (type == AI_STREAM_END) {
        // end
    }
}

OPERATE_RET ai_audio_demo_init(VOID_T)
{
    OPERATE_RET rt = OPRT_OK;

    AI_AGENT_CFG_T ai_agent_cfg = {
        .biz_code = TY_BIZCODE_AI_CHAT,
        .ai_text_cb = __ai_agent_txt_cb,
        // .ai_audio_cb = __ai_agent_audio_cb,
    };
    AUDIO_INPUT_CFG_T ai_input_cfg = {
        .ai_trigger_mode = AI_TRIGGER_MODE_HOLD,
        .ai_trigger_pin = TUYA_GPIO_NUM_12,
        .ai_trigger_timeout = 30,
        .spk_en_pin = TUYA_GPIO_NUM_28
    };
    AUDIO_PLAYER_CFG_T ai_player_cfg = {
        .rsvd = 0,
    };

    TUYA_CALL_ERR_RETURN(ai_audio_agent_init(&ai_agent_cfg));
    TUYA_CALL_ERR_RETURN(ai_audio_input_init(&ai_input_cfg));
    TUYA_CALL_ERR_RETURN(ai_audio_player_init(&ai_player_cfg));

    ty_subscribe_event(EVENT_DEVOS_STATE_CHANGE, "audio.demo", __devos_state_evt, 0);

    return rt;
}
