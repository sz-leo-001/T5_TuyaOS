#ifndef __TKL_AUDIO_ENC_H__
#define __TKL_AUDIO_ENC_H__

#include "tuya_cloud_types.h"
#include "tkl_ipc.h"
#include "tuya_ai_encoder.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef OPERATE_RET (*TKL_AUDIO_ENC_HANDLE)(VOID *para);

typedef VOID_T (*TKL_AUDIO_ENC_IPC_CB)(VOID *buf, UINT_T len, VOID *args);

OPERATE_RET tkl_audio_enc_client_init(VOID);

OPERATE_RET tkl_audio_enc_server_init(TKL_AUDIO_ENC_HANDLE enc_handle);

OPERATE_RET tkl_audio_enc_deinit(VOID);

OPERATE_RET tkl_audio_enc_request(VOID *enc_para);

OPERATE_RET tkl_audio_enc_ipc_func_cb(TKL_IPC_HANDLE handle, UINT8_T *buf, UINT32_T buf_len);

#ifdef __cplusplus
}
#endif

#endif // __TKL_AUDIO_ENC_H__
