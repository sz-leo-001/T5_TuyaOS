#include "tkl_asr.h"
#include "tkl_ipc.h"

typedef VOID_T (*TKL_IPC_EVENT_CB)(VOID *buf, UINT_T len, VOID *args);

static TKL_IPC_EVENT_CB tuya_ipc_asr_cb;
static void *tuya_ipc_asr_args;

OPERATE_RET tkl_asr_init(TKL_IPC_EVENT_CB cb, void *args)
{
    tuya_ipc_asr_cb     = cb;
    tuya_ipc_asr_args   = args;

    return OPRT_OK;
}

extern TKL_IPC_HANDLE __ipc_handle[2];
OPERATE_RET tkl_asr_send(const UINT8_T *buf, UINT32_T buf_len)
{
    return tkl_ipc_send(__ipc_handle[0], buf, buf_len);
}

OPERATE_RET tkl_asr_ipc_func_cb(TKL_IPC_HANDLE handle, UINT8_T *buf, UINT32_T buf_len)
{
    if (tuya_ipc_asr_cb) {
        tuya_ipc_asr_cb(buf, buf_len, tuya_ipc_asr_args);
    }
    return OPRT_OK;
}

