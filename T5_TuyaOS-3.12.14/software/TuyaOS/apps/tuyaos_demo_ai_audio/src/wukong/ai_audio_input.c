/**
 * @file ai_audio_input.c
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

#include "tkl_gpio.h"
#include "tkl_audio.h"
#include "tkl_memory.h"
#include "tkl_thread.h"
#include "tal_queue.h"
#include "tal_thread.h"
#include "tal_system.h"
#include "tal_mutex.h"
#include "tal_semaphore.h"
#include "tuya_ringbuf.h"
#include "uni_log.h"
#include "ai_audio_input.h"
#include "ai_audio_agent.h"
#include "ai_audio_player.h"
#include "ai_audio_demo_cfg.h"
#include "./board/ai_board.h"

#define MAX_EVENT_CNT (128)
#define MAX_EVENT_TIMEOUT (100)
#define MAX_INPUT_RINGBUG_SIZE (128*1024)
#define MAX_INPUT_BUF_SIZE (16*1024)
#define AI_AUDIO_INPUT_TIMEOUT (30) // 30s

typedef enum {
    RECORDER_STATUS_IDLE,
    RECORDER_STATUS_START,
    RECORDER_STATUS_PROC,
    RECORDER_STATUS_STOPPING,
    RECORDER_STATUS_STOPPED,
} RECORDER_STATUS_E;

typedef struct {
    AUDIO_INPUT_CFG_T cfg;

    THREAD_HANDLE thread;
    QUEUE_HANDLE queue;
    SEM_HANDLE sem;
    BOOL_T is_running;

    RECORDER_STATUS_E recorder_state;
    TUYA_RINGBUFF_T ringbuf;
    MUTEX_HANDLE ringbuf_mutex;
    CHAR_T *input_buf;
} AUDIO_INPUT_CTX_T;

STATIC AUDIO_INPUT_CTX_T audio_input_ctx;

STATIC INT_T __audio_frame_put(TKL_AUDIO_FRAME_INFO_T *pframe)
{
    if((audio_input_ctx.recorder_state != RECORDER_STATUS_PROC) && (audio_input_ctx.recorder_state != RECORDER_STATUS_STOPPING)) {
        return 1;
    }

    if(pframe->pbuf == NULL || pframe->buf_size == 0) {
        return 1;
    }

    INT_T ret = 0;
    tal_mutex_lock(audio_input_ctx.ringbuf_mutex);
    ret = tuya_ring_buff_write(audio_input_ctx.ringbuf, pframe->pbuf, pframe->buf_size);
    tal_mutex_unlock(audio_input_ctx.ringbuf_mutex);

    if(ret != pframe->buf_size) {
        PR_ERR("ring buf write failed %d %d", ret, pframe->buf_size);
        audio_input_ctx.recorder_state = RECORDER_STATUS_STOPPED;
        return 1;
    }

    return 0;
}

STATIC VOID __audio_key_irq_cb(VOID *args)
{
    if(audio_input_ctx.is_running) {
        audio_input_ctx.recorder_state = RECORDER_STATUS_START;
    }
}

STATIC OPERATE_RET _audio_input_mic_init(AUDIO_INPUT_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;
    TKL_AUDIO_CONFIG_T config = {0};
    AI_BOARD_CFG_T board_cfg = {0};

    if((cfg->ai_trigger_mode == AI_TRIGGER_MODE_ONE_SHOT) ||
        (cfg->ai_trigger_mode == AI_TRIGGER_MODE_FREE)) {
            board_cfg.vad = TRUE;
    } else {
        board_cfg.vad = FALSE;
    }
    ai_board_init(&board_cfg);

    config.enable = cfg->ai_trigger_mode == AI_TRIGGER_MODE_FREE ? 1 : 0;
    config.ai_chn = 0;
    config.sample = AI_AUDIO_INPUT_SAMPLE_RATE;
    config.spk_sample = 16000;
    config.datebits = AI_AUDIO_INPUT_SAMPLE_BITS;
    config.channel = AI_AUDIO_INPUT_CHANNEL;
    config.codectype = TKL_CODEC_AUDIO_PCM;
    config.card = TKL_AUDIO_TYPE_BOARD;
    config.spk_gpio = cfg->spk_en_pin;
    config.spk_gpio_polarity = TUYA_GPIO_LEVEL_LOW;
    config.put_cb = __audio_frame_put;

    TUYA_CALL_ERR_RETURN(tkl_ai_init(&config, 0));
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    TUYA_CALL_ERR_RETURN(tkl_ai_start(0, 0));
#endif
    return rt;
}

STATIC OPERATE_RET _audio_input_key_init(AUDIO_INPUT_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;

    TUYA_GPIO_BASE_CFG_T key_cfg = {
        .mode = TUYA_GPIO_PULLUP,
        .direct = TUYA_GPIO_INPUT,
        .level = TUYA_GPIO_LEVEL_HIGH
    };
    TUYA_GPIO_IRQ_T irq_cfg = {
        .mode = TUYA_GPIO_IRQ_FALL,
        .cb = __audio_key_irq_cb,
        .arg = NULL,
    };
    TUYA_CALL_ERR_RETURN(tkl_gpio_init(cfg->ai_trigger_pin, &key_cfg));
    TUYA_CALL_ERR_RETURN(tkl_gpio_irq_init(cfg->ai_trigger_pin, &irq_cfg));
    TUYA_CALL_ERR_RETURN(tkl_gpio_irq_enable(cfg->ai_trigger_pin));

    return rt;
}

STATIC VOID _ai_input_thread(void* arg)
{
    OPERATE_RET rt = OPRT_OK;
    TUYA_GPIO_LEVEL_E level = TUYA_GPIO_LEVEL_NONE;
    RECORDER_STATUS_E cur_state = RECORDER_STATUS_IDLE;
    audio_input_ctx.is_running = TRUE;

    TKL_AUDIO_FRAME_INFO_T frame = {0};
    memset(&frame, 0, sizeof(TKL_AUDIO_FRAME_INFO_T));
    frame.pbuf = audio_input_ctx.input_buf;
    frame.buf_size = MAX_INPUT_BUF_SIZE;

    UINT32_T lazy_input = 0;

    while(audio_input_ctx.is_running) {
        cur_state = audio_input_ctx.recorder_state;
        switch(cur_state) {
            case RECORDER_STATUS_START: {
                PR_DEBUG("[recorder] start");
                if(ai_audio_player_is_playing()) {
                    ai_audio_agent_upload_ctrl(AI_EVENT_CHAT_BREAK, 0);
                    ai_audio_player_stop(TRUE);
                }

                if(ai_audio_agent_is_ready()) {
                    ai_audio_agent_upload_ctrl(AI_EVENT_START, 0);
                    ai_audio_agent_upload_stream(AI_PT_AUDIO, AI_STREAM_START, NULL, 0);
    
                    audio_input_ctx.recorder_state = RECORDER_STATUS_PROC;
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
#else
                    tkl_ai_start(0, 0);
#endif
                }
            }
                break;
            case RECORDER_STATUS_PROC: {
                if(audio_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_HOLD) {
                    level = TUYA_GPIO_LEVEL_NONE;
                    tkl_gpio_read(audio_input_ctx.cfg.ai_trigger_pin, &level);
                    if(level == TUYA_GPIO_LEVEL_HIGH) {
                        PR_DEBUG("[recorder] stopping");
                        audio_input_ctx.recorder_state = RECORDER_STATUS_STOPPING;
                        lazy_input = 0;
                    }
                }

                tal_mutex_lock(audio_input_ctx.ringbuf_mutex);
                rt = tuya_ring_buff_read(audio_input_ctx.ringbuf, audio_input_ctx.input_buf, MAX_INPUT_BUF_SIZE);
                tal_mutex_unlock(audio_input_ctx.ringbuf_mutex);
                if(rt > 0) ai_audio_agent_upload_stream(AI_PT_AUDIO, AI_STREAM_ING, audio_input_ctx.input_buf, rt);
            }
                break;
            case RECORDER_STATUS_STOPPING: {
                if(lazy_input++ < 30) {
                    tal_mutex_lock(audio_input_ctx.ringbuf_mutex);
                    rt = tuya_ring_buff_read(audio_input_ctx.ringbuf, audio_input_ctx.input_buf, MAX_INPUT_BUF_SIZE);
                    tal_mutex_unlock(audio_input_ctx.ringbuf_mutex);
                    if(rt > 0) ai_audio_agent_upload_stream(AI_PT_AUDIO, AI_STREAM_ING, audio_input_ctx.input_buf, rt);
                } else {
                    audio_input_ctx.recorder_state = RECORDER_STATUS_STOPPED;
                }
            }
                break;
            case RECORDER_STATUS_STOPPED: {
                PR_DEBUG("[recorder] stopped");
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
#else
                tkl_ai_stop(0, 0);
#endif
                ai_audio_agent_upload_stream(AI_PT_AUDIO, AI_STREAM_END, NULL, 0);
                ai_audio_agent_upload_ctrl(AI_EVENT_PAYLOADS_END, AI_PT_AUDIO);
                ai_audio_agent_upload_ctrl(AI_EVENT_END, 0);

                tal_mutex_lock(audio_input_ctx.ringbuf_mutex);
                tuya_ring_buff_reset(audio_input_ctx.ringbuf);
                tal_mutex_unlock(audio_input_ctx.ringbuf_mutex);

                audio_input_ctx.recorder_state = RECORDER_STATUS_IDLE;
            }
                break;
            case RECORDER_STATUS_IDLE:
                break;
            default:
                break;
        }

        if(cur_state == RECORDER_STATUS_IDLE) {
            tal_system_sleep(MAX_EVENT_TIMEOUT);
        } else {
            tal_system_sleep(10);
        }
    }
}

OPERATE_RET ai_audio_input_init(AUDIO_INPUT_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;

    memcpy(&audio_input_ctx.cfg, cfg, SIZEOF(AUDIO_INPUT_CFG_T));
    audio_input_ctx.recorder_state = RECORDER_STATUS_IDLE;

    TUYA_CALL_ERR_RETURN(_audio_input_key_init(cfg));
    TUYA_CALL_ERR_RETURN(_audio_input_mic_init(cfg));

    TUYA_CALL_ERR_RETURN(tal_mutex_create_init(&audio_input_ctx.ringbuf_mutex));
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    audio_input_ctx.input_buf = tkl_system_psram_malloc(MAX_INPUT_BUF_SIZE);
    TUYA_CHECK_NULL_RETURN(audio_input_ctx.input_buf, OPRT_MALLOC_FAILED);
    TUYA_CALL_ERR_RETURN(tuya_ring_buff_create(MAX_INPUT_RINGBUG_SIZE, OVERFLOW_PSRAM_STOP_TYPE, &audio_input_ctx.ringbuf));
    TUYA_CALL_ERR_RETURN(tkl_thread_create_in_psram(&audio_input_ctx.thread, "ai_input", 1024 * 16, THREAD_PRIO_2, _ai_input_thread, NULL));
#else
    audio_input_ctx.input_buf = tkl_system_malloc(MAX_INPUT_BUF_SIZE);
    TUYA_CHECK_NULL_RETURN(audio_input_ctx.input_buf, OPRT_MALLOC_FAILED);
    TUYA_CALL_ERR_RETURN(tuya_ring_buff_create(MAX_INPUT_RINGBUG_SIZE, OVERFLOW_STOP_TYPE, &audio_input_ctx.ringbuf));
    TUYA_CALL_ERR_RETURN(tkl_thread_create(&audio_input_ctx.thread, "ai_input", 1024 * 16, THREAD_PRIO_2, _ai_input_thread, NULL));
#endif

    return rt;
}

AI_TRIGGER_MODE_E ai_audio_input_get_trigger_mode(VOID)
{
    return audio_input_ctx.cfg.ai_trigger_mode;
}
