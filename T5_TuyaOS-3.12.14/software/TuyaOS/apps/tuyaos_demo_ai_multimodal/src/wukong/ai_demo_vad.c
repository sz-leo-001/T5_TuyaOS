/**
 * @file ai_demo_vad.c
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

#include "uni_log.h"
#include "ai_demo_vad.h"
#include "tuya_ringbuf.h"
#include "tkl_memory.h"
#include "tal_mutex.h"
#include "tal_sw_timer.h"
#include "tal_time_service.h"
#include "./board/tkl_vad.h"
#include "tuya_ai_output.h"
#include "tuya_ai_agent.h"
#include "tuya_ai_input.h"

#define MAX_DATA_BUF_SIZE (4 * 1024)
#define MAX_VAD_RINGBUF_SIZE (32 * 1024)
#define VAD_ACTIVE_CHECK_TIMEOUT (ai_vad_ctx.cfg.vad_end_threshold_ms)
#define VAD_HOLDING_TIMEOUT (ai_vad_ctx.cfg.wakeup_timeout_s * 1000)

typedef struct {
    AI_DEMO_VAD_CFG_T cfg;
    VAD_STATE_E state;
    AI_VAD_PIPE_CB pipe;
    AI_VAD_STATE_CB state_cb;

    TUYA_RINGBUFF_T ringbuf;
    MUTEX_HANDLE ringbuf_mutex;
    UINT8_T *data_buf;

    TIMER_ID vad_active_timer;
    TIMER_ID vad_holding_timer;
    UINT32_T vad_timeout_cnt;
} AI_VAD_CTX_T;

STATIC AI_VAD_CTX_T ai_vad_ctx;

STATIC VOID __vad_status_change(TKL_VAD_STATUS_E vad_status)
{
    if(VAD_STATE_IDLE == ai_vad_ctx.state) {
        return ;
    }

    // PR_DEBUG("[vad] status: %d", vad_status);

    if (vad_status == TKL_VAD_STATUS_ACTIVE) {
        ai_vad_ctx.vad_timeout_cnt++;
        if(ai_vad_ctx.state != VAD_STATE_ACTIVE) {
            PR_DEBUG("[vad] active");

            tal_mutex_lock(ai_vad_ctx.ringbuf_mutex);
            ai_vad_ctx.state = VAD_STATE_ACTIVE;
            ai_vad_ctx.state_cb(ai_vad_ctx.state);
            tal_sw_timer_start(ai_vad_ctx.vad_holding_timer, VAD_HOLDING_TIMEOUT, TAL_TIMER_ONCE);
            tal_sw_timer_start(ai_vad_ctx.vad_active_timer, VAD_ACTIVE_CHECK_TIMEOUT, TAL_TIMER_ONCE);
            tal_mutex_unlock(ai_vad_ctx.ringbuf_mutex);
        }
    } else if (vad_status == TKL_VAD_STATUS_UNACTIVE) {

    }
}

STATIC VOID __vad_active_timeout_cb(TIMER_ID timer_id, VOID_T *arg)
{
    tal_mutex_lock(ai_vad_ctx.ringbuf_mutex);
    tal_sw_timer_start(ai_vad_ctx.vad_holding_timer, VAD_HOLDING_TIMEOUT, TAL_TIMER_ONCE);
    if(ai_vad_ctx.vad_timeout_cnt == 0) {
        PR_DEBUG("[vad] unactive");
        if (ai_vad_ctx.state == VAD_STATE_ACTIVE) {
            ai_vad_ctx.state = VAD_STATE_HOLDING;
            ai_vad_ctx.state_cb(ai_vad_ctx.state);
        }
    } else {
        ai_vad_ctx.vad_timeout_cnt = 0;
        tal_sw_timer_start(ai_vad_ctx.vad_active_timer, VAD_ACTIVE_CHECK_TIMEOUT, TAL_TIMER_ONCE);
    }
    tal_mutex_unlock(ai_vad_ctx.ringbuf_mutex);
}

STATIC VOID __vad_holding_timeout_cb(TIMER_ID timer_id, VOID_T *arg)
{
    if(FALSE == tuya_ai_output_is_playing()) {
        PR_DEBUG("[vad] timeout");
        ai_vad_ctx.state = VAD_STATE_TIMEOUT;
        ai_vad_ctx.state_cb(ai_vad_ctx.state);
    } else {
        PR_DEBUG("[vad] timeout reset");
        tal_sw_timer_start(ai_vad_ctx.vad_holding_timer, VAD_HOLDING_TIMEOUT, TAL_TIMER_ONCE);
    }
}

OPERATE_RET ai_demo_vad_init(AI_DEMO_VAD_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;

    memcpy(&ai_vad_ctx.cfg, cfg, sizeof(AI_DEMO_VAD_CFG_T));
    ai_vad_ctx.state = VAD_STATE_IDLE;
    TUYA_CALL_ERR_RETURN(tal_sw_timer_create(__vad_active_timeout_cb, NULL, &ai_vad_ctx.vad_active_timer));
    TUYA_CALL_ERR_RETURN(tal_sw_timer_create(__vad_holding_timeout_cb, NULL, &ai_vad_ctx.vad_holding_timer));
    TUYA_CALL_ERR_RETURN(tal_mutex_create_init(&ai_vad_ctx.ringbuf_mutex));
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    ai_vad_ctx.data_buf = tkl_system_psram_malloc(MAX_DATA_BUF_SIZE);
    TUYA_CHECK_NULL_RETURN(ai_vad_ctx.data_buf, OPRT_MALLOC_FAILED);
    TUYA_CALL_ERR_RETURN(tuya_ring_buff_create(MAX_VAD_RINGBUF_SIZE, OVERFLOW_PSRAM_STOP_TYPE, &ai_vad_ctx.ringbuf));
#else
    ai_vad_ctx.data_buf = tkl_system_malloc(MAX_DATA_BUF_SIZE);
    TUYA_CHECK_NULL_RETURN(ai_vad_ctx.data_buf, OPRT_MALLOC_FAILED);
    TUYA_CALL_ERR_RETURN(tuya_ring_buff_create(MAX_VAD_RINGBUF_SIZE, OVERFLOW_STOP_TYPE, &ai_vad_ctx.ringbuf));
#endif

    TKL_VAD_CFG_T tkl_vad_cfg = {
        .start_threshold_ms = cfg->vad_start_threshold_ms,
        .end_threshold_ms = cfg->vad_end_threshold_ms,
        .silence_threshold_ms = 0,
        .sample_rate = 16000,
        .channel = 1,
        .vad_frame_duration = 20,
        .on_vad_status_change = __vad_status_change,
    };
    return tkl_vad_init(&tkl_vad_cfg);
}

OPERATE_RET ai_demo_vad_start(VOID)
{
    PR_DEBUG("[vad] start %d", ai_vad_ctx.state);

    tal_sw_timer_start(ai_vad_ctx.vad_holding_timer, VAD_HOLDING_TIMEOUT, TAL_TIMER_ONCE);

    if(ai_vad_ctx.state != VAD_STATE_IDLE) {
        return OPRT_OK;
    }

    tal_mutex_lock(ai_vad_ctx.ringbuf_mutex);
    ai_vad_ctx.state = VAD_STATE_START;
    ai_vad_ctx.state_cb(ai_vad_ctx.state);
    tal_mutex_unlock(ai_vad_ctx.ringbuf_mutex);

    return tkl_vad_start();
}

OPERATE_RET ai_demo_vad_stop(VOID)
{
    PR_DEBUG("[vad] stop %d", ai_vad_ctx.state);

    if(ai_vad_ctx.state == VAD_STATE_IDLE) {
        return OPRT_OK;
    }

    tal_mutex_lock(ai_vad_ctx.ringbuf_mutex);
    tuya_ring_buff_reset(ai_vad_ctx.ringbuf); // clear ringbuf
    ai_vad_ctx.state = VAD_STATE_IDLE;
    tal_sw_timer_stop(ai_vad_ctx.vad_active_timer);
    tal_sw_timer_stop(ai_vad_ctx.vad_holding_timer);
    ai_vad_ctx.state_cb(ai_vad_ctx.state);
    tal_mutex_unlock(ai_vad_ctx.ringbuf_mutex);

    return tkl_vad_stop();
}

OPERATE_RET ai_demo_vad_write(UINT8_T *data, UINT_T len)
{
    if(ai_vad_ctx.state == VAD_STATE_IDLE) {
        return OPRT_OK;
    }

    INT_T ret = 0;

    tal_mutex_lock(ai_vad_ctx.ringbuf_mutex);
    if(ai_vad_ctx.state == VAD_STATE_ACTIVE) {
        while(tuya_ring_buff_used_size_get(ai_vad_ctx.ringbuf) > 0) { // empty ringbuf first
            ret = tuya_ring_buff_read(ai_vad_ctx.ringbuf, ai_vad_ctx.data_buf, MAX_DATA_BUF_SIZE);
            if(ret > 0) {
                ai_vad_ctx.pipe(ai_vad_ctx.data_buf, ret);
            }
        }
        ai_vad_ctx.pipe(data, len);
    } else {
        while(tuya_ring_buff_free_size_get(ai_vad_ctx.ringbuf) < len) { // wait for free space
            tuya_ring_buff_read(ai_vad_ctx.ringbuf, ai_vad_ctx.data_buf, MAX_DATA_BUF_SIZE);
        }
        ret = tuya_ring_buff_write(ai_vad_ctx.ringbuf, data, len);
    }
    tal_mutex_unlock(ai_vad_ctx.ringbuf_mutex);

    return tkl_vad_write(data, len);
}

VOID ai_demo_vad_set_pipe(AI_VAD_PIPE_CB pipe)
{
    ai_vad_ctx.pipe = pipe;
}

VOID ai_demo_vad_set_state_cb(AI_VAD_STATE_CB cb)
{
    ai_vad_ctx.state_cb = cb;
}
