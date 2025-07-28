/**
 * @file tkl_asr_n.c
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
#include "tkl_asr_n.h"

#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
extern OPERATE_RET tkl_asrn_init_T5(TKL_ASR_CFG_T *cfg);
extern OPERATE_RET tkl_asrn_start_T5(VOID);
extern OPERATE_RET tkl_asrn_stop_T5(VOID);
extern OPERATE_RET tkl_asrn_write_T5(UINT8_T *data, UINT_T len);
#endif

OPERATE_RET tkl_asrn_init(TKL_ASR_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    rt = tkl_asrn_init_T5(cfg);
#else
#endif
    return rt;
}

OPERATE_RET tkl_asrn_start(VOID)
{
    OPERATE_RET rt = OPRT_OK;
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    rt = tkl_asrn_start_T5();
#else
#endif
    return rt;
}

OPERATE_RET tkl_asrn_stop(VOID)
{
    OPERATE_RET rt = OPRT_OK;
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    rt = tkl_asrn_stop_T5();
#else
#endif
    return rt;
}

OPERATE_RET tkl_asrn_write(UINT8_T *data, UINT_T len)
{
    OPERATE_RET rt = OPRT_OK;
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    rt = tkl_asrn_write_T5(data, len);
#else
#endif
    return rt;
}
