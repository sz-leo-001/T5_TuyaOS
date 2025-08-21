/**
 * @file tkl_player_T5.c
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

#include "ai_demo_cfg.h"
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
#include "uni_log.h"
#include "tkl_audio.h"
#include "tkl_player.h"
#include "tkl_memory.h"
#include "tal_mutex.h"
#include "tal_memory.h"
#include "tal_system.h"
#include <driver/aud_dac_types.h>
#include <driver/aud_dac.h>
#include <driver/dma.h>
#include <driver/audio_ring_buff.h>
#include <modules/mp3dec.h>

#define MP3_HEAD_SIZE (10)
#define PCM_SIZE_MAX		(MAX_NSAMP * MAX_NCHAN * MAX_NGRAN * 2)

typedef struct {
    BOOL_T is_playing;
    BOOL_T is_first_frame;
    HMP3Decoder decoder;
    UCHAR_T *pcm_buf;
} T5_PLAYER_CONTEXT;

extern VOID_T* tkl_system_psram_malloc(CONST SIZE_T size);
extern VOID_T tkl_system_psram_free(VOID_T* ptr);

STATIC T5_PLAYER_CONTEXT T5_player_ctx;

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

OPERATE_RET tkl_player_init_T5(TKL_STREAM_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;

    T5_player_ctx.is_playing = FALSE;
    MP3SetBuffMethodAlwaysFourAlignedAccess(tkl_system_psram_malloc, tkl_system_psram_free, tkl_system_memset);
    T5_player_ctx.pcm_buf = tkl_system_psram_malloc(PCM_SIZE_MAX);
    TUYA_CHECK_NULL_RETURN(T5_player_ctx.pcm_buf, OPRT_MALLOC_FAILED);

    return rt;
}

OPERATE_RET tkl_player_deinit_T5(VOID)
{
    return OPRT_OK;
}

OPERATE_RET tkl_player_start_T5(VOID)
{
    T5_player_ctx.is_playing = TRUE;
    T5_player_ctx.is_first_frame = TRUE;
    if(T5_player_ctx.decoder) {
        MP3FreeDecoder(T5_player_ctx.decoder);
        T5_player_ctx.decoder = NULL;
    }
    T5_player_ctx.decoder = MP3InitDecoder();
    return OPRT_OK;
}

OPERATE_RET tkl_player_stop_T5(VOID)
{
    T5_player_ctx.is_playing = FALSE;
    if(T5_player_ctx.decoder) {
        MP3FreeDecoder(T5_player_ctx.decoder);
        T5_player_ctx.decoder = NULL;
    }
    tkl_ao_clear_buffer(TKL_AUDIO_TYPE_BOARD, 0);
    return OPRT_OK;
}

INT_T tkl_player_write_stream_T5(UINT8_T *data, UINT_T len)
{
    if(T5_player_ctx.is_playing == FALSE) {
        return OPRT_COM_ERROR;
    }

    INT_T ret = 0;
    INT_T offset = 0;
    MP3FrameInfo frame_info = {0};
    TKL_AUDIO_FRAME_INFO_T frame = {0};

    if(T5_player_ctx.is_first_frame) {
        if(len < MP3_HEAD_SIZE) {
            return len;
        }   

        INT_T id3_size = __mp3_find_id3(data);
        if(len < id3_size) {
            return len;
        }

        data += id3_size;
        len -= id3_size;
        T5_player_ctx.is_first_frame = FALSE;
    }

    offset = MP3FindSyncWord(data, len);
    if(offset < 0) {
        // TAL_PR_ERR("MP3FindSyncWord not find!");
        return 0;
    }

    data += offset;
    len -= offset;

    ret = MP3Decode(T5_player_ctx.decoder, &data, &len, (SHORT_T *)T5_player_ctx.pcm_buf, 0);
    if(ret != ERR_MP3_NONE) {
        if(ret == ERR_MP3_INDATA_UNDERFLOW) {
            return len + offset;
        } else {
            TAL_PR_ERR("MP3Decode failed, ret=%d, offset=%d, len=%d", ret, offset, len);
            return 0;
        }
    }

    MP3GetLastFrameInfo(T5_player_ctx.decoder, &frame_info);
    frame.pbuf = (CHAR_T *)T5_player_ctx.pcm_buf;
    frame.used_size = frame_info.outputSamps * frame_info.bitsPerSample / 8;
    if(tuya_ai_output_is_playing()) {
        ret = tkl_ao_put_frame(0, 0, NULL, &frame);
        if(ret != OPRT_OK) {
            TAL_PR_ERR("tkl_ao_put_frame failed, ret=%d", ret);
            return 0;
        }
    }

    return len;
}
#endif
