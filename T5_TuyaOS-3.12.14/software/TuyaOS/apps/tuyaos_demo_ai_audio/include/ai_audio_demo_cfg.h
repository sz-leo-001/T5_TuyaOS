/**
 * @file ai_audio_demo_cfg.h
 * @brief 
 * @version 0.1
 * @date 2025-03-28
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

#ifndef __AI_AUDIO_DEMO_CFG_H__
#define __AI_AUDIO_DEMO_CFG_H__

#include "tuya_cloud_types.h"
#include "tkl_audio.h"
#include "tkl_media.h"

/* ================= audio input ================= */
#define AI_AUDIO_INPUT_CODEC TKL_CODEC_AUDIO_PCM  // Change this to the audio input type you are using

// Used when AI_AUDIO_INPUT_CODEC == AI_AUDIO_INPUT_TYPE_PCM
#define AI_AUDIO_INPUT_SAMPLE_RATE          TKL_AUDIO_SAMPLE_16K
#define AI_AUDIO_INPUT_SAMPLE_BITS          TKL_AUDIO_DATABITS_16
#define AI_AUDIO_INPUT_CHANNEL              TKL_AUDIO_CHANNEL_MONO

/* ================= audio output ================= */
#define AI_AUDIO_OUTPUT_CODEC TKL_CODEC_AUDIO_PCM  // Change this to the audio output type you are using

// Used when AI_AUDIO_OUTPUT_CODEC == TKL_CODEC_AUDIO_PCM
#define AI_AUDIO_OUTPUT_SAMPLE_RATE          TKL_AUDIO_SAMPLE_16K
#define AI_AUDIO_OUTPUT_SAMPLE_BITS          TKL_AUDIO_DATABITS_16
#define AI_AUDIO_OUTPUT_CHANNEL              TKL_AUDIO_CHANNEL_MONO

#endif // __AI_AUDIO_DEMO_CFG_H__
