/**
 * @file tkl_player.h
 * @brief 
 * @version 0.1
 * @date 2025-03-26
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

#ifndef __TKL_PLAYER_H__
#define __TKL_PLAYER_H__

#include "tuya_cloud_types.h"

typedef enum {
    STRAEM_CODEC_PCM,
    STRAEM_CODEC_MP3,
    STRAEM_CODEC_OPUS,

    STRAEM_CODEC_MAX
} STREAM_CODEC_E;

typedef struct {
    STREAM_CODEC_E codec;
} TKL_STREAM_CFG_T;

OPERATE_RET tkl_player_init(TKL_STREAM_CFG_T *cfg);

OPERATE_RET tkl_player_deinit(VOID);

OPERATE_RET tkl_player_start(VOID);

OPERATE_RET tkl_player_stop(VOID);

// Return the length of the data that has not been processed, or error code
INT_T tkl_player_write_stream(UINT8_T *data, UINT_T len);

OPERATE_RET tkl_player_set_volume(UINT_T volume);

OPERATE_RET tkl_player_get_volume(UINT_T *volume);

#endif // __TKL_PLAYER_H__
