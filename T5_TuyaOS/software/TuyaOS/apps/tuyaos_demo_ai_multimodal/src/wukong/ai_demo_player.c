/**
 * @file ai_player.c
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
#include "mqc_app.h"
#include "tuya_ws_db.h"
#include "tal_system.h"
#include "ai_demo_player.h"
#include "tuya_ai_output.h"
#include "tuya_ai_agent.h"
#include "tuya_devos_utils.h"
#include "./board/tkl_player.h"
#include "./assets/media_src.h"

#define MQTT_PROTOCOL_AUDIO (9000)
#define DEFAULT_VALUME 40
#define VOLUME_STEP 10
#define KV_VOLUME_KEY "kv.volume"
typedef struct {
    AI_DEMO_PLAYER_CFG_T cfg;
    UINT_T volume;
} AI_PLAYER_CTX_T;

STATIC AI_PLAYER_CTX_T ai_player_ctx;

STATIC VOID __player_volume_init(VOID)
{
    OPERATE_RET rt = OPRT_OK;
    BYTE_T *value = NULL;
    UINT_T len = 0;

    rt = wd_common_read(KV_VOLUME_KEY, &value, &len);
    if(OPRT_OK == rt) {
        wd_common_free_data(value);
        ai_player_ctx.volume = *(UINT_T *)value;
    } else {
        ai_player_ctx.volume = DEFAULT_VALUME;
    }

    tkl_player_set_volume(ai_player_ctx.volume);
}

STATIC INT_T __get_lang_code(VOID)
{
    INT_T lang = 0;
    CHAR_T *region = get_gw_region();
    if (0 == strlen(region)) {
        CHAR_T ccode[COUNTRY_CODE_LEN] = {0};
        tal_wifi_get_country_code(ccode);
        lang = (NULL != strstr(ccode, "CN")? 0 : 1);
    } else {
        lang = (NULL != strstr(region, "AY")? 0 : 1);
    }

    return lang;
}

/*
{
	"data": {
		"bizType": "EVENT",
		"data": {
			"data": {
				"eventId": "5c9391ea-a81c-4aa2-98f3-a6ad-fff41970",
				"time": 1747878626100
			},
			"type": "asrInterrupt"
		},
		"bizId": "a07fa977-1ab8-478d-8325-44e5-a337f2a5"
	},
	"protocol": 9000,
	"s": 1548305,
	"t": 1747878626
}
*/
STATIC OPERATE_RET __mqtt_audio_cb(IN ty_cJSON *root_json)
{
    ty_cJSON * item = ty_cJSON_GetObjectItem(root_json, "data");
    item = ty_cJSON_GetObjectItem(item, "bizType");
    if(item && ty_cJSON_IsString(item)) {
        if(strcmp(item->valuestring, "EVENT") == 0) {
            item = ty_cJSON_GetObjectItem(root_json, "data");
            item = ty_cJSON_GetObjectItem(item, "data");
            item = ty_cJSON_GetObjectItem(item, "type");
            if(item && ty_cJSON_IsString(item) && strcmp(item->valuestring, "asrInterrupt") == 0) {
                tuya_ai_output_stop(TRUE);
            }
        }
    }
    return OPRT_OK;
}

OPERATE_RET ai_demo_player_init(AI_DEMO_PLAYER_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;
    TKL_STREAM_CFG_T stream_cfg = {
        .codec = STRAEM_CODEC_MP3,
    };

    memcpy(&ai_player_ctx.cfg, cfg, sizeof(AI_DEMO_PLAYER_CFG_T));
    TUYA_CALL_ERR_RETURN(tkl_player_init(&stream_cfg));
    __player_volume_init();

    // mqc_app_register_cb(MQTT_PROTOCOL_AUDIO, __mqtt_audio_cb);

    return OPRT_OK;
}

OPERATE_RET ai_demo_player_alert(ALERT_TYPE_E type)
{
    UINT8_T lang = __get_lang_code(); // 0: Chinese, 1: English
    CONST BYTE_T *audio_data = NULL;
    UINT32_T audio_size = 0;

    PR_DEBUG("[player] alert type: %d", type);

    switch(type) {
    case ALART_TYPE_POWER_ON:
        break;
    case ALART_TYPE_NOT_ACTIVE:
        break;
    case ALART_TYPE_NETWORK_CFG:
        audio_data = (lang == 0) ? media_src_network_config_zh : media_src_network_config_en;
        audio_size = (lang == 0) ? sizeof(media_src_network_config_zh) : sizeof(media_src_network_config_en);
        break;
    case ALART_TYPE_NETWORK_CONNECTED:
        audio_data = (lang == 0) ? media_src_network_conn_success_zh : media_src_network_conn_success_en;
        audio_size = (lang == 0) ? sizeof(media_src_network_conn_success_zh) : sizeof(media_src_network_conn_success_en);
        break;
    case ALART_TYPE_NETWORK_FAIL:
        break;
    case ALART_TYPE_NETWORK_DISCONNECT:
        audio_data = (lang == 0) ? media_src_network_reconfigure_zh : media_src_network_reconfigure_en;
        audio_size = (lang == 0) ? sizeof(media_src_network_reconfigure_zh) : sizeof(media_src_network_reconfigure_en);
        break;
    case ALART_TYPE_BATTERY_LOW:
        break;
    case ALART_TYPE_PLEASE_AGAIN:
        audio_data = (lang == 0) ? media_src_please_again_zh : media_src_please_again_en;
        audio_size = (lang == 0) ? sizeof(media_src_please_again_zh) : sizeof(media_src_please_again_en);
        break;
    case ALART_TYPE_LONG_KEY_TALK:
        audio_data = (lang == 0) ? media_src_long_press_dialogue_zh : media_src_long_press_dialogue_en;
        audio_size = (lang == 0) ? sizeof(media_src_long_press_dialogue_zh) : sizeof(media_src_long_press_dialogue_en);
        break;
    case ALART_TYPE_KEY_TALK:
        audio_data = (lang == 0) ? media_src_key_dialogue_zh : media_src_key_dialogue_en;
        audio_size = (lang == 0) ? sizeof(media_src_key_dialogue_zh) : sizeof(media_src_key_dialogue_en);
        break;
    case ALART_TYPE_WAKEUP_TALK:
        audio_data = (lang == 0) ? media_src_wake_dialogue_zh : media_src_wake_dialogue_en;
        audio_size = (lang == 0) ? sizeof(media_src_wake_dialogue_zh) : sizeof(media_src_wake_dialogue_en);
        break;
    case ALART_TYPE_RANDOM_TALK:
        audio_data = (lang == 0) ? media_src_random_dialogue_zh : media_src_random_dialogue_en;
        audio_size = (lang == 0) ? sizeof(media_src_random_dialogue_zh) : sizeof(media_src_random_dialogue_en);
        break;
    case ALART_TYPE_WAKEUP:
        audio_data = (lang == 0) ? media_src_wakeup_zh : media_src_wakeup_en;
        audio_size = (lang == 0) ? sizeof(media_src_wakeup_zh) : sizeof(media_src_wakeup_en);
        break;
    case ALART_TYPE_VOLUME:
        break;
    default:
        return OPRT_COM_ERROR;
        break;
    }

    if(audio_data) {
        tuya_ai_output_start();
        tuya_ai_output_write(AI_PT_AUDIO, audio_data, audio_size);
        tuya_ai_output_stop(FALSE);
    }

    return OPRT_OK;
}

OPERATE_RET ai_demo_player_set_volume(UINT_T volume)
{
    PR_DEBUG("[player] set volume %d", volume);

    ai_player_ctx.volume = volume;
    tkl_player_set_volume(volume);
    wd_common_write(KV_VOLUME_KEY, (BYTE_T *)&volume, sizeof(UINT_T));
    return OPRT_OK;
}

OPERATE_RET ai_demo_player_volume_up(VOID)
{
    if(ai_player_ctx.volume <= (100 - VOLUME_STEP)) {
        ai_demo_player_set_volume(ai_player_ctx.volume + VOLUME_STEP);
    }

    return ai_demo_player_alert(ALART_TYPE_VOLUME);
}

OPERATE_RET ai_demo_player_volume_down(VOID)
{
    if(ai_player_ctx.volume >= VOLUME_STEP) {
        ai_demo_player_set_volume(ai_player_ctx.volume - VOLUME_STEP);
    }

    return ai_demo_player_alert(ALART_TYPE_VOLUME);
}

OPERATE_RET ai_demo_player_mute(BOOL_T mute)
{
    if(mute) {
        tkl_player_set_volume(0);
    } else {
        tkl_player_set_volume(ai_player_ctx.volume);
    }

    return ai_demo_player_alert(ALART_TYPE_VOLUME);
}
