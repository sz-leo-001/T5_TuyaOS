/**
 * @file tkl_asr_n_T5.c
 * @brief 
 * @version 0.1
 * @date 2025-04-29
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

#include "ai_demo_cfg.h"
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
#include "tkl_asr.h"
#include "tkl_asr_n.h"
#include "tuya_ai_asr.h"

STATIC VOID (*on_asr_result)(UINT32_T resvd) = NULL;

STATIC VOID_T __asr_evt_cb(VOID *buf, UINT_T len, VOID *args)
{
    UINT8_T *event = (UINT8_T *)buf;

    if (on_asr_result) {
        on_asr_result(*event);
    }
}

OPERATE_RET tkl_asrn_init_T5(TKL_ASR_CFG_T *cfg)
{
    on_asr_result = cfg->asr_cb;
    return tkl_asr_init(__asr_evt_cb, NULL);
}

OPERATE_RET tkl_asrn_start_T5(VOID)
{
    OPERATE_RET rt = OPRT_OK;

    return rt;
}

OPERATE_RET tkl_asrn_stop_T5(VOID)
{
    OPERATE_RET rt = OPRT_OK;

    return rt;
}

OPERATE_RET tkl_asrn_write_T5(UINT8_T *data, UINT_T len)
{
    return tuya_asr_msg((char *)data, len);
}

BOOL_T tuya_asr_enable(VOID_T)
{
    return TRUE;
}

#endif
