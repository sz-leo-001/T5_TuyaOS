#ifndef __TKL_AUDIO_ENC_H__
#define __TKL_AUDIO_ENC_H__

#include "tuya_cloud_types.h"
#include "tkl_ipc.h"
#include "tuya_ai_encoder.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef OPERATE_RET (*TKL_AUDIO_ENC_HANDLE)(VOID *para);

OPERATE_RET tkl_audio_enc_init(VOID);

OPERATE_RET tkl_audio_enc_deinit(VOID);

OPERATE_RET tkl_audio_enc_proc(VOID *enc_para);

OPERATE_RET tkl_audio_enc_req_handle(TKL_IPC_HANDLE handle, UINT8_T *buf, UINT32_T buf_len);

OPERATE_RET tkl_audio_enc_resp_handle(TKL_IPC_HANDLE handle, UINT8_T *buf, UINT32_T buf_len);

#ifdef __cplusplus
}
#endif

#endif // __TKL_AUDIO_ENC_H__
