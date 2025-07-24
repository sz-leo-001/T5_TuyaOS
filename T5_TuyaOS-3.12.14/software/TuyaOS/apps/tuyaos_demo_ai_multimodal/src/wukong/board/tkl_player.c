/**
 * @file tkl_player.c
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

#include "tkl_audio.h"
#include "tkl_player.h"
#include "uni_log.h"
#include "../ai_demo_player.h"
#include "ai_demo_cfg.h"
#undef ENABLE_EXT_RAM // disable HELIX in T5

#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
extern OPERATE_RET tkl_player_init_T5(TKL_STREAM_CFG_T *cfg);
extern OPERATE_RET tkl_player_deinit_T5(VOID);
extern OPERATE_RET tkl_player_start_T5(VOID);
extern OPERATE_RET tkl_player_stop_T5(VOID);
extern INT_T tkl_player_write_stream_T5(UINT8_T *data, UINT_T len);
#else
#include "mp3dec.h"
#include "tkl_memory.h"

#define MP3_HEAD_SIZE (10)
#define PCM_SIZE_MAX		(MAX_NSAMP * MAX_NCHAN * MAX_NGRAN * 2)
typedef struct {
    BOOL_T is_first_frame;
    HMP3Decoder decoder;
    UCHAR_T *pcm_buf;
    VOID *handle;
} TKL_PLAYER_CONTEXT;

STATIC TKL_PLAYER_CONTEXT tkl_player_ctx;

STATIC INT_T __mp3_find_id3(UCHAR_T *buf)
{
    CHAR_T tag_header[MP3_HEAD_SIZE];
    INT_T tag_size = 0;

    memcpy(tag_header, buf, sizeof(tag_header));

    if (tag_header[0] == 'I' && tag_header[1] == 'D' && tag_header[2] == '3') {
        tag_size = ((tag_header[6] & 0x7F) << 21) | ((tag_header[7] & 0x7F) << 14) | ((tag_header[8] & 0x7F) << 7) | (tag_header[9] & 0x7F);
        PR_DEBUG("ID3 tag_size = %d", tag_size);
        return tag_size + sizeof(tag_header);
    } else {
        // tag_header ignored
        return 0;
    }
}

INT_T __tkl_player_write_stream(UINT8_T *data, UINT_T len)
{
    INT_T ret = 0;
    INT_T offset = 0;
    MP3FrameInfo frame_info = {0};
    TKL_AUDIO_FRAME_INFO_T frame = {0};

    if(tkl_player_ctx.is_first_frame) {
        if(len < MP3_HEAD_SIZE) {
            return len;
        }   

        INT_T id3_size = __mp3_find_id3(data);
        if(len < id3_size) {
            return len;
        }

        data += id3_size;
        len -= id3_size;
        tkl_player_ctx.is_first_frame = FALSE;
    }

    offset = MP3FindSyncWord(data, len);
    if(offset < 0) {
        // TAL_PR_ERR("MP3FindSyncWord not find!");
        return 0;
    }

    data += offset;
    len -= offset;

    ret = MP3Decode(tkl_player_ctx.decoder, &data, &len, (SHORT_T *)tkl_player_ctx.pcm_buf, 0);
    if(ret != ERR_MP3_NONE) {
        if(ret == ERR_MP3_INDATA_UNDERFLOW) {
            return len + offset;
        } else {
            TAL_PR_ERR("MP3Decode failed, ret=%d, offset=%d, len=%d", ret, offset, len);
            return 0;
        }
    }

    MP3GetLastFrameInfo(tkl_player_ctx.decoder, &frame_info);
    frame.type = TKL_AUDIO_FRAME;
    frame.codectype = TKL_CODEC_AUDIO_PCM;
    frame.sample = AI_AUDIO_OUTPUT_SAMPLE_RATE;
    frame.datebits = AI_AUDIO_OUTPUT_SAMPLE_BITS;
    frame.channel = AI_AUDIO_OUTPUT_CHANNEL;
    frame.pbuf = (CHAR_T *)tkl_player_ctx.pcm_buf;
    frame.used_size = frame_info.outputSamps * frame_info.bitsPerSample / 8;
    if(tuya_ai_output_is_playing()) {
        ret = tkl_ao_put_frame(0, 0, tkl_player_ctx.handle, &frame);
        if(ret != OPRT_OK) {
            TAL_PR_ERR("tkl_ao_put_frame failed, ret=%d", ret);
            return 0;
        }
    }

    return len;
}

#endif

OPERATE_RET tkl_player_init(TKL_STREAM_CFG_T *cfg)
{
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    return tkl_player_init_T5(cfg);
#else
    MP3SetBufferFunc(tkl_system_malloc, tkl_system_free);
    tkl_player_ctx.pcm_buf = tkl_system_malloc(PCM_SIZE_MAX);

    TKL_AUDIO_CONFIG_T audio_output_cfg = {0};
    audio_output_cfg.codectype = AI_AUDIO_OUTPUT_CODEC;
    audio_output_cfg.sample = AI_AUDIO_OUTPUT_SAMPLE_RATE;
    audio_output_cfg.datebits = AI_AUDIO_OUTPUT_SAMPLE_BITS;
    audio_output_cfg.channel = AI_AUDIO_OUTPUT_CHANNEL;
    return tkl_ao_init(&audio_output_cfg, 1, &tkl_player_ctx.handle);
#endif
}

OPERATE_RET tkl_player_deinit(VOID)
{
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    return tkl_player_deinit_T5();
#else
    tkl_system_free(tkl_player_ctx.pcm_buf);
    tkl_player_ctx.pcm_buf = NULL;
    return tkl_ao_uninit(tkl_player_ctx.handle);
#endif
}

OPERATE_RET tkl_player_start(VOID)
{
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    return tkl_player_start_T5();
#else
    tkl_player_ctx.is_first_frame = TRUE;
    tkl_player_ctx.decoder = MP3InitDecoder();
    return tkl_ao_start(TKL_AUDIO_TYPE_BOARD, 0, tkl_player_ctx.handle);
#endif
}

OPERATE_RET tkl_player_stop(VOID)
{
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    return tkl_player_stop_T5();
#else
    if(tkl_player_ctx.decoder) {
        MP3FreeDecoder(tkl_player_ctx.decoder);
        tkl_player_ctx.decoder = NULL;
    }
    return tkl_ao_stop(TKL_AUDIO_TYPE_BOARD, 0, tkl_player_ctx.handle);
#endif
}

INT_T tkl_player_write_stream(UINT8_T *data, UINT_T len)
{
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
    return tkl_player_write_stream_T5(data, len);
#else
    return __tkl_player_write_stream(data, len);
#endif
}

OPERATE_RET tkl_player_set_volume(UINT_T volume)
{
    return tkl_ao_set_vol(TKL_AUDIO_TYPE_BOARD, 0, NULL, volume);
}

OPERATE_RET tkl_player_get_volume(UINT_T *volume)
{
    return tkl_ao_get_vol(TKL_AUDIO_TYPE_BOARD, 0, NULL, (INT_T *)volume);
}
