/**
 * @file ai_audio_player.c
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
#include "tuya_ws_db.h"
#include "tkl_thread.h"
#include "tkl_memory.h"
#include "tal_system.h"
#include "tal_thread.h"
#include "tal_mutex.h"
#include "tuya_ringbuf.h"
#include "ai_audio_player.h"
#include "./board/tkl_player.h"
#include "./assets/media_src.h"

#define KV_VOLUME_KEY "kv.volume"
#define MAX_PLAYER_RINGBUF_SIZE (64*1024)
#define MAX_PLAYER_BUF_SIZE (2*1024)
#define MAX_EVENT_TIMEOUT (100)

typedef enum {
    PLAYER_STATUS_STOPPED,
    PLAYER_STATUS_PLAYING,
    PLAYER_STATUS_STOPPING,
    PLAYER_STATUS_IDLE,
    PLAYER_STATUS_MAX
} PLAYER_STATUS_E;

typedef struct {
    AUDIO_PLAYER_CFG_T cfg;

    THREAD_HANDLE thread;
    BOOL_T is_running;

    PLAYER_STATUS_E status;
    TUYA_RINGBUFF_T ringbuf;
    MUTEX_HANDLE ringbuf_mutex;
    CHAR_T *player_buf;
    UINT32_T offset;
} AUDIO_PLAYER_CTX_T;

STATIC AUDIO_PLAYER_CTX_T audio_player_ctx;

STATIC VOID __player_volume_init(VOID)
{
    OPERATE_RET rt = OPRT_OK;
    UINT_T volume = 40;
    BYTE_T *value = NULL;
    UINT_T len = 0;

    rt = wd_common_read(KV_VOLUME_KEY, &value, &len);
    if(OPRT_OK == rt) {
        wd_common_free_data(value);
        volume = *(UINT_T *)value;
    }

    tkl_player_set_volume(volume);
}

STATIC VOID _ai_player_thread(void* arg)
{
    OPERATE_RET rt = OPRT_OK;
    PLAYER_STATUS_E cur_state = PLAYER_STATUS_STOPPED;
    PLAYER_STATUS_E last_state = PLAYER_STATUS_STOPPED;
    audio_player_ctx.is_running = TRUE;
    audio_player_ctx.offset = 0;

    while(audio_player_ctx.is_running) {
        cur_state = audio_player_ctx.status;
        switch(cur_state) {
            case PLAYER_STATUS_PLAYING:
            case PLAYER_STATUS_STOPPING: {
                tal_mutex_lock(audio_player_ctx.ringbuf_mutex);
                rt = tuya_ring_buff_read(audio_player_ctx.ringbuf, audio_player_ctx.player_buf + audio_player_ctx.offset, MAX_PLAYER_BUF_SIZE - audio_player_ctx.offset);
                tal_mutex_unlock(audio_player_ctx.ringbuf_mutex);

                if((PLAYER_STATUS_PLAYING == cur_state) && (0 == rt) && (0 == audio_player_ctx.offset)) {
                    tal_system_sleep(10);
                    continue;
                }

                audio_player_ctx.offset += rt;

                rt = tkl_player_write_stream((UINT8_T *)audio_player_ctx.player_buf, audio_player_ctx.offset);
                if(rt > 0) { // buf is not completely consumed
                    memmove(audio_player_ctx.player_buf, audio_player_ctx.player_buf + (audio_player_ctx.offset - rt), rt);
                    audio_player_ctx.offset = rt;
                } else if(rt == 0){
                    audio_player_ctx.offset = 0;
                    if((cur_state == PLAYER_STATUS_STOPPING) && (tuya_ring_buff_used_size_get(audio_player_ctx.ringbuf) == 0)) {
                        PR_DEBUG("[player] stop done");
                        audio_player_ctx.status = PLAYER_STATUS_STOPPED;
                        tal_system_sleep(300); // wait for audio output done
                    }
                } else {
                    PR_DEBUG("[player] stop error");
                    audio_player_ctx.status = PLAYER_STATUS_STOPPED;

                    tal_mutex_lock(audio_player_ctx.ringbuf_mutex);
                    tuya_ring_buff_reset(audio_player_ctx.ringbuf);
                    tal_mutex_unlock(audio_player_ctx.ringbuf_mutex);
                }
            }
                break;
            case PLAYER_STATUS_STOPPED: {
                audio_player_ctx.offset = 0;
                if(last_state != PLAYER_STATUS_STOPPED) {
                    tkl_player_stop();
                }
            }
                break;
            case PLAYER_STATUS_IDLE: {
                tal_system_sleep(MAX_EVENT_TIMEOUT);
            }
                break;
            default:
                break;
        }

        last_state = cur_state;

        if(cur_state == PLAYER_STATUS_STOPPED) {
            tal_system_sleep(MAX_EVENT_TIMEOUT);
        } else {
            // tal_system_sleep(10);
        }
    }
}

OPERATE_RET ai_audio_player_init(AUDIO_PLAYER_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;
    TKL_STREAM_CFG_T stream_cfg = {
        .codec = STRAEM_CODEC_MP3,
    };

    memcpy(&audio_player_ctx.cfg, cfg, sizeof(AUDIO_PLAYER_CFG_T));
    audio_player_ctx.status = PLAYER_STATUS_STOPPED;

    TUYA_CALL_ERR_RETURN(tkl_player_init(&stream_cfg));
    __player_volume_init();

    TUYA_CALL_ERR_RETURN(tal_mutex_create_init(&audio_player_ctx.ringbuf_mutex));
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    audio_player_ctx.player_buf = tkl_system_psram_malloc(MAX_PLAYER_BUF_SIZE);
    TUYA_CHECK_NULL_RETURN(audio_player_ctx.player_buf, OPRT_MALLOC_FAILED);
    TUYA_CALL_ERR_RETURN(tuya_ring_buff_create(MAX_PLAYER_RINGBUF_SIZE, OVERFLOW_PSRAM_STOP_TYPE, &audio_player_ctx.ringbuf));
    TUYA_CALL_ERR_RETURN(tkl_thread_create_in_psram(&audio_player_ctx.thread, "ai_player", 1024 * 8, THREAD_PRIO_1, _ai_player_thread, NULL));
#else
    audio_player_ctx.player_buf = tkl_system_malloc(MAX_PLAYER_BUF_SIZE);
    TUYA_CHECK_NULL_RETURN(audio_player_ctx.player_buf, OPRT_MALLOC_FAILED);
    TUYA_CALL_ERR_RETURN(tuya_ring_buff_create(MAX_PLAYER_RINGBUF_SIZE, OVERFLOW_STOP_TYPE, &audio_player_ctx.ringbuf));
    TUYA_CALL_ERR_RETURN(tkl_thread_create(&audio_player_ctx.thread, "ai_player", 1024 * 8, THREAD_PRIO_1, _ai_player_thread, NULL));
#endif

    return OPRT_OK;
}

OPERATE_RET ai_audio_player_alert(ALERT_TYPE_E type)
{
    UINT8_T lang = 0; // 0: Chinese, 1: English
    CONST BYTE_T *audio_data = NULL;
    UINT32_T audio_size = 0;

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
        audio_data = (lang == 0) ? media_src_long_press_dialogue_zh : media_src_long_press_dialogue_zh;
        audio_size = (lang == 0) ? sizeof(media_src_long_press_dialogue_zh) : sizeof(media_src_long_press_dialogue_zh);
        break;
    case ALART_TYPE_KEY_TALK:
        audio_data = (lang == 0) ? media_src_key_dialogue_zh : media_src_key_dialogue_zh;
        audio_size = (lang == 0) ? sizeof(media_src_key_dialogue_zh) : sizeof(media_src_key_dialogue_zh);
        break;
    case ALART_TYPE_WAKEUP_TALK:
        audio_data = (lang == 0) ? media_src_wake_dialogue_zh : media_src_wake_dialogue_zh;
        audio_size = (lang == 0) ? sizeof(media_src_wake_dialogue_zh) : sizeof(media_src_wake_dialogue_zh);
        break;
    case ALART_TYPE_RANDOM_TALK:
        audio_data = (lang == 0) ? media_src_random_dialogue_zh : media_src_random_dialogue_zh;
        audio_size = (lang == 0) ? sizeof(media_src_random_dialogue_zh) : sizeof(media_src_random_dialogue_zh);
        break;
    case ALART_TYPE_WAKEUP:
        audio_data = (lang == 0) ? media_src_wakeup_zh : media_src_wakeup_zh;
        audio_size = (lang == 0) ? sizeof(media_src_wakeup_zh) : sizeof(media_src_wakeup_zh);
        break;
    default:
        return OPRT_COM_ERROR;
        break;
    }

    if(audio_data) {
        ai_audio_player_start();
        ai_audio_player_write((UINT8_T *)audio_data, audio_size);
        ai_audio_player_stop(FALSE);
    }

    return OPRT_OK;
}

OPERATE_RET ai_audio_player_start(VOID)
{
    PR_DEBUG("[player] start. status:%d", audio_player_ctx.status);

    if(audio_player_ctx.status != PLAYER_STATUS_STOPPED) {
        ai_audio_player_stop(TRUE);
        tal_system_sleep(MAX_EVENT_TIMEOUT);
    }

    audio_player_ctx.status = PLAYER_STATUS_PLAYING;
    return tkl_player_start();
}

OPERATE_RET ai_audio_player_stop(BOOL_T force)
{
    PR_DEBUG("[player] stop. force:%d status:%d", force, audio_player_ctx.status);

    if(audio_player_ctx.status == PLAYER_STATUS_STOPPED) {
        return OPRT_OK;
    }

    if(force) {
        audio_player_ctx.status = PLAYER_STATUS_IDLE;

        tal_mutex_lock(audio_player_ctx.ringbuf_mutex);
        tuya_ring_buff_reset(audio_player_ctx.ringbuf);
        tal_mutex_unlock(audio_player_ctx.ringbuf_mutex);

        tkl_player_stop();
    } else {
        audio_player_ctx.status = PLAYER_STATUS_STOPPING;
    }

    return OPRT_OK;
}

OPERATE_RET ai_audio_player_write(UINT8_T *data, UINT_T len)
{
    INT_T rt = 0;
    INT_T cnt = 0;

    if(audio_player_ctx.status == PLAYER_STATUS_STOPPED) {
        return OPRT_OK;
    }

    tal_mutex_lock(audio_player_ctx.ringbuf_mutex);
    rt = tuya_ring_buff_write(audio_player_ctx.ringbuf, data, len);
    tal_mutex_unlock(audio_player_ctx.ringbuf_mutex);

    while(rt != len) {
        tal_system_sleep(10);

        data += rt;
        len -= rt;
        rt = 0;

        tal_mutex_lock(audio_player_ctx.ringbuf_mutex);
        rt = tuya_ring_buff_write(audio_player_ctx.ringbuf, data, len);
        tal_mutex_unlock(audio_player_ctx.ringbuf_mutex);

        if(cnt ++ > 500) {
            PR_ERR("player ring buf write failed");
            break;
        }
    }

    return OPRT_OK;
}

OPERATE_RET ai_audio_player_set_volume(UINT_T volume)
{
    PR_DEBUG("[player] set volume %d", volume);

    tkl_player_set_volume(volume);
    wd_common_write(KV_VOLUME_KEY, (BYTE_T *)&volume, sizeof(UINT_T));
    return OPRT_OK;
}

BOOL_T ai_audio_player_is_playing(VOID)
{
    return (audio_player_ctx.status == PLAYER_STATUS_PLAYING) || (audio_player_ctx.status == PLAYER_STATUS_STOPPING);
}
