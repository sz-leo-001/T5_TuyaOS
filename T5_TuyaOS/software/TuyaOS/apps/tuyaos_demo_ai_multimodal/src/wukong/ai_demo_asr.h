/**
 * @file ai_demo_asr.h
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

#ifndef __AI_DEMO_ASR_H__
#define __AI_DEMO_ASR_H__

#include "tuya_cloud_types.h"

typedef struct {
    VOID (*asr_cb)(UINT32_T result); // ASR callback when result is ready
} AI_DEMO_ASR_CFG_T;

OPERATE_RET ai_demo_asr_init(AI_DEMO_ASR_CFG_T *cfg);

OPERATE_RET ai_demo_asr_start(VOID);

OPERATE_RET ai_demo_asr_stop(VOID);

OPERATE_RET ai_demo_asr_write(UINT8_T *data, UINT_T len);

#endif // __AI_DEMO_ASR_H__
