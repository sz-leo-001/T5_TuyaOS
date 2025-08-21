#ifndef __TUYA_AI_ENCODER_H__
#define __TUYA_AI_ENCODER_H__

#include "tuya_cloud_types.h"
#include "tuya_ai_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

// Encoder information structure
typedef struct {
    AI_AUDIO_CODEC_TYPE encode_type;
    UINT_T sample_rate;
    BYTE_T channels;
    UINT_T bits_per_sample;
} TUYA_AI_ENCODER_INFO_T;

// Encoder handle type
typedef VOID *AI_ENCODE_HANDLE_T;

// Encoder data output callback function type
typedef OPERATE_RET (*AI_ENCODER_DATA_OUT_CB)(AI_AUDIO_CODEC_TYPE codec_type, UCHAR_T *data, UINT_T len, void *usr_data);

// Encoder interface structure
typedef struct {
    AI_ENCODE_HANDLE_T handle;
    CHAR_T *name;
    OPERATE_RET (*create)(AI_ENCODE_HANDLE_T *handle, TUYA_AI_ENCODER_INFO_T *info);
    OPERATE_RET (*destroy)(AI_ENCODE_HANDLE_T handle);
    OPERATE_RET (*encode)(AI_ENCODE_HANDLE_T handle, UCHAR_T *in_buf, UINT_T in_len, AI_ENCODER_DATA_OUT_CB cb, void *usr_data);
} TUYA_AI_ENCODER_T;

#ifdef __cplusplus
}
#endif

#endif // __TUYA_AI_ENCODER_H__
