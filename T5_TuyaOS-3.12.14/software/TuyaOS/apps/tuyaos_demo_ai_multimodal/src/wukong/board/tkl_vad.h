/**
 * @file tkl_vad.h
 * @brief 
 * @version 0.1
 * @date 2025-04-24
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

#ifndef __TKL_VAD_H__
#define __TKL_VAD_H__

#include "tuya_cloud_types.h"

typedef enum {
    TKL_VAD_STATUS_IDLE,       // VAD idle
    TKL_VAD_STATUS_ACTIVE,     // VAD detected
    TKL_VAD_STATUS_UNACTIVE,   // VAD not detected
    TKL_VAD_STATUS_MAX
} TKL_VAD_STATUS_E;

typedef struct {
    UINT32_T start_threshold_ms;   // VAD start threshold
    UINT32_T end_threshold_ms;     // VAD end threshold
    UINT32_T silence_threshold_ms; // VAD silence threshold
    UINT32_T sample_rate;          // VAD sample rate
    UINT32_T channel;              // VAD channel
    UINT32_T vad_frame_duration;   // VAD frame duration
    VOID (*on_vad_status_change)(TKL_VAD_STATUS_E vad_status); // VAD status change callback
} TKL_VAD_CFG_T;

OPERATE_RET tkl_vad_init(TKL_VAD_CFG_T *cfg);

OPERATE_RET tkl_vad_deinit(VOID);

OPERATE_RET tkl_vad_start(VOID);

OPERATE_RET tkl_vad_stop(VOID);

OPERATE_RET tkl_vad_write(UINT8_T *data, UINT_T len);

#endif // __TKL_VAD_H__
