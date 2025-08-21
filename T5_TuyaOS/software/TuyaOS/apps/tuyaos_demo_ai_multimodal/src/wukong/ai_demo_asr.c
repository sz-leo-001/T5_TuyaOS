/**
 * @file ai_demo_asr.c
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

#include "uni_log.h"
#include "ai_demo_asr.h"
#include "./board/tkl_asr_n.h"

typedef struct{
    AI_DEMO_ASR_CFG_T cfg;
} AI_ASR_CTX_T;

STATIC AI_ASR_CTX_T ai_asr_ctx;

OPERATE_RET ai_demo_asr_init(AI_DEMO_ASR_CFG_T *cfg)
{
    memcpy(&ai_asr_ctx.cfg, cfg, sizeof(AI_DEMO_ASR_CFG_T));

    TKL_ASR_CFG_T tkl_asr_cfg = {
        .asr_cb = ai_asr_ctx.cfg.asr_cb,
    };
    return tkl_asrn_init(&tkl_asr_cfg);
}

OPERATE_RET ai_demo_asr_start(VOID)
{
    return tkl_asrn_start();
}

OPERATE_RET ai_demo_asr_stop(VOID)
{
    return tkl_asrn_stop();
}

OPERATE_RET ai_demo_asr_write(UINT8_T *data, UINT_T len)
{
    return tkl_asrn_write(data, len);
}
