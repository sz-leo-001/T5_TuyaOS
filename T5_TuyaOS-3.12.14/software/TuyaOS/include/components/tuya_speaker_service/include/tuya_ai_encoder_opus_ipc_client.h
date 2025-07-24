#ifndef __TUYA_AI_ENCODER_OPUS_IPC_CLIENT_H__
#define __TUYA_AI_ENCODER_OPUS_IPC_CLIENT_H__

#include "tuya_cloud_types.h"
#include "tuya_ai_encoder.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    IPC_AUDIO_ENC_OPS_NONE = 0,          // 无操作
    IPC_AUDIO_ENC_OPS_CREATE,            // 创建编码器
    IPC_AUDIO_ENC_OPS_ENCODE,            // 编码操作
    IPC_AUDIO_ENC_OPS_DESTROY,           // 销毁编码器
} IPC_AUDIO_ENC_OPS_E;

typedef enum {
    IPC_AUDIO_ENC_TYPE_UNKNOWN = 0,    // 未知类型
    IPC_AUDIO_ENC_TYPE_OPUS,
} IPC_AUDIO_ENC_TYPE_E;

typedef struct {
    IPC_AUDIO_ENC_OPS_E ops;
    IPC_AUDIO_ENC_TYPE_E type;          // 编码类型
    TUYA_AI_ENCODER_INFO_T info;        // 编码配置
    AI_ENCODE_HANDLE_T handle;          // 编码器句柄
    INT16_T *buf;                       // 输入缓冲区
    UINT32_T buf_len;                   // 输入缓冲区长度
    INT8_T  *out_buf;                   // 输出缓冲区
    UINT32_T out_buf_len;               // 输出缓冲区长度
    UINT32_T out_len;                   // 输出数据长度
} IPC_AUDIO_ENC_PARA_T;

OPERATE_RET tuya_ai_encoder_opus_client_handle(VOID *para);

#ifdef __cplusplus
}
#endif

#endif // __TUYA_AI_ENCODER_OPUS_IPC_CLIENT_H__
