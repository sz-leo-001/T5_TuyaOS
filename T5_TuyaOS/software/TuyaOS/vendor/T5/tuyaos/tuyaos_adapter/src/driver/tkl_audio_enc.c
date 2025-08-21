#include "tkl_audio_enc.h"
#include "tkl_ipc.h"
#include "tkl_thread.h"
#include "tkl_system.h"
#include "tkl_semaphore.h"
#include "tkl_queue.h"
#include <os/mem.h>

STATIC BOOL_T s_is_start = FALSE;
STATIC TKL_THREAD_HANDLE s_thread;
STATIC TKL_QUEUE_HANDLE s_queue;
STATIC TKL_AUDIO_ENC_HANDLE s_enc_handle = NULL;
extern TKL_IPC_HANDLE __ipc_handle[2];
typedef struct {
    VOID *enc_para;                     // Pointer to the audio encoder parameters
    TKL_SEM_HANDLE sem;                 // Semaphore for synchronization
    OPERATE_RET *op_ret;                // Operation return value
} TKL_AUDIO_ENC_MSG_SYNC_T;

STATIC TKL_AUDIO_ENC_IPC_CB s_audio_enc_ipc_cb;
STATIC VOID *s_audio_enc_ipc_args;

STATIC OPERATE_RET __audio_enc_server_handle(VOID *buf, UINT_T len, VOID *args);
STATIC OPERATE_RET __audio_enc_client_handle(VOID *buf, UINT_T len, VOID *args);
extern OPERATE_RET tkl_ipc_send_no_sync(TKL_IPC_HANDLE handle, CONST UINT8_T *buf, UINT32_T buf_len);
extern void bk_printf(const char *fmt, ...);
#define TKL_ENC_DBG(format, ... ) do { bk_printf(format, ##__VA_ARGS__); bk_printf("\r\n"); } while (0)

STATIC OPERATE_RET __enc_proc_resp(TKL_AUDIO_ENC_MSG_SYNC_T *msg_sync)
{
    if (msg_sync == NULL || msg_sync->enc_para == NULL) {
        return OPRT_INVALID_PARM; // Invalid parameters
    }

    struct ipc_msg_s send_msg = {0};
    send_msg.type = TKL_IPC_TYPE_AUDIO_ENC;
    memcpy(send_msg.buf32, msg_sync, sizeof(TKL_AUDIO_ENC_MSG_SYNC_T));
    send_msg.len = sizeof(TKL_AUDIO_ENC_MSG_SYNC_T);

    // Send the response message back to the IPC handle
    OPERATE_RET ret = tkl_ipc_send(__ipc_handle[0], (UINT8_T *)&send_msg, sizeof(send_msg));
    if (ret != OPRT_OK) {
        TKL_ENC_DBG("Error: tkl_ipc_send failed, %d", ret);
        return OPRT_COM_ERROR; // Return error if IPC send failed
    }

    return OPRT_OK; // Return success
}

STATIC VOID __enc_task(VOID *args)
{
    while (1) {
        // Wait for messages
        TKL_AUDIO_ENC_MSG_SYNC_T msg_sync = {0};
        OPERATE_RET ret = tkl_queue_fetch(s_queue, &msg_sync, TKL_QUEUE_WAIT_FROEVER);
        if (ret != OPRT_OK) {
            TKL_ENC_DBG("Error: tkl_queue_receive failed, %d", ret);
            continue; // Continue to wait for the next message
        }
        if (s_enc_handle) {
            ret = s_enc_handle(msg_sync.enc_para); // Call the audio encoder handle function
        } else {
            TKL_ENC_DBG("Error: enc_handle is not set");
            ret = OPRT_NOT_SUPPORTED; // Return error if handle is NULL
        }
        if (ret != OPRT_OK) {
            TKL_ENC_DBG("Error: enc_handle failed, %d", ret);
        }
        *msg_sync.op_ret = ret; // Set the operation return value
        // send reponse back to the IPC handle
        __enc_proc_resp(&msg_sync); // Send response back to the IPC handle
    }
}

STATIC OPERATE_RET __tkl_audio_enc_init(TKL_AUDIO_ENC_IPC_CB cb, VOID *args)
{
    s_audio_enc_ipc_cb = cb;
    s_audio_enc_ipc_args = args;
}

// init in cpu0
OPERATE_RET tkl_audio_enc_client_init(VOID)
{
    __tkl_audio_enc_init(__audio_enc_client_handle, NULL);
}

// init in cpu1
OPERATE_RET tkl_audio_enc_server_init(TKL_AUDIO_ENC_HANDLE enc_handle)
{
    __tkl_audio_enc_init(__audio_enc_server_handle, NULL);
    s_enc_handle = enc_handle; // Set the audio encoder handle
}

STATIC OPERATE_RET __server_start(VOID)
{
    if (s_is_start) {
        return OPRT_OK; // Already initialized
    }

    OPERATE_RET rt;

    // Initialize queue
    rt = tkl_queue_create_init(&s_queue, sizeof(TKL_AUDIO_ENC_MSG_SYNC_T), 10);
    if (rt != OPRT_OK) {
        TKL_ENC_DBG("Error: tkl_queue_create_init failed, %d", rt);
        return rt; // Return error if queue creation failed
    }

    // create the audio encoder task
    rt = tkl_thread_create_in_psram(&s_thread, "tkl_audio_enc", 1024 * 30, 4, __enc_task, NULL);
    if (rt != OPRT_OK) {
        TKL_ENC_DBG("Error: tkl_thread_create failed, %d", rt);
        tkl_queue_free(s_queue); // Release queue if thread creation failed
        return rt; // Return error if thread creation failed
    }
    s_is_start = TRUE; // Mark as initialized
    return OPRT_OK; // Return success
}

OPERATE_RET tkl_audio_enc_deinit(VOID)
{
    if (!s_is_start) {
        return OPRT_OK; // Not initialized, nothing to do
    }

    if (s_thread) {
        tkl_thread_release(s_thread); // Release the thread
        s_thread = NULL; // Clear the thread handle
    }
    if (s_queue) {
        tkl_queue_free(s_queue); // Free the queue
        s_queue = NULL; // Clear the queue handle
    }
    s_enc_handle = NULL; // Clear the audio encoder handle
    s_is_start = FALSE; // Mark as deinitialized
    return OPRT_OK; // Return success
}

OPERATE_RET tkl_audio_enc_request(VOID *enc_para)
{
    OPERATE_RET ret = OPRT_OK;
    OPERATE_RET op_ret = OPRT_OK;
    TKL_AUDIO_ENC_MSG_SYNC_T msg_sync = {0};
    ret = tkl_semaphore_create_init(&msg_sync.sem, 0, 1);
    if (ret != OPRT_OK) {
        return ret; // Return error if semaphore creation failed
    }
    msg_sync.enc_para = enc_para; // Set the encoder parameters
    msg_sync.op_ret = &op_ret; // Pointer to store the operation return value

    struct ipc_msg_s send_msg = {0};
    send_msg.type = TKL_IPC_TYPE_AUDIO_ENC;
    memcpy(send_msg.buf32, &msg_sync, sizeof(TKL_AUDIO_ENC_MSG_SYNC_T));
    send_msg.len = sizeof(TKL_AUDIO_ENC_MSG_SYNC_T);
    ret = tkl_ipc_send_no_sync(__ipc_handle[0], (UINT8_T *)&send_msg, sizeof(send_msg));
    if (ret != OPRT_OK) {
        TKL_ENC_DBG("Error: tkl_ipc_send failed, %d", ret);
        return OPRT_COM_ERROR;
    }

    // wait for the semaphore to be released
    ret = tkl_semaphore_wait(msg_sync.sem, TKL_SEM_WAIT_FOREVER); // Wait forever
    if (ret != OPRT_OK) {
        TKL_ENC_DBG("Error: tkl_semaphore_wait failed, %d", ret);
        goto exit; // Return error if semaphore wait failed
    }

    ret = *msg_sync.op_ret; // Get the operation return value from the message sync
exit:
    tkl_semaphore_release(msg_sync.sem);
    return ret;
}

STATIC OPERATE_RET __audio_enc_server_handle(VOID *buf, UINT_T len, VOID *args)
{
    if (buf == NULL || len == 0) {
        return OPRT_INVALID_PARM;
    }

    OPERATE_RET ret = OPRT_OK;

    if (!s_is_start) {
        ret = __server_start();
        if (ret != OPRT_OK) {
            TKL_ENC_DBG("Error: __server_start failed, %d", ret);
            return ret; // Return error if initialization failed
        }
    }

    struct ipc_msg_s *send_msg = (struct ipc_msg_s *)buf;
    TKL_AUDIO_ENC_MSG_SYNC_T *msg_sync = (TKL_AUDIO_ENC_MSG_SYNC_T *)send_msg->buf32;

    // post the audio encoder parameters to the queue
    ret = tkl_queue_post(s_queue, msg_sync, TKL_SEM_WAIT_FOREVER);
    if (ret != OPRT_OK) {
        TKL_ENC_DBG("Error: tkl_queue_post failed, %d", ret);
        return ret; // Return error if queue post failed
    }
    return OPRT_OK; // Return success after posting to the queue
}

STATIC OPERATE_RET __audio_enc_client_handle(VOID *buf, UINT_T len, VOID *args)
{
    if (buf == NULL || len == 0) {
        return OPRT_INVALID_PARM; // Invalid parameters
    }
    struct ipc_msg_s *send_msg = (struct ipc_msg_s *)buf;

    TKL_AUDIO_ENC_MSG_SYNC_T *msg_sync = (TKL_AUDIO_ENC_MSG_SYNC_T *)send_msg->buf32;
    if (msg_sync == NULL || msg_sync->enc_para == NULL) {
        return OPRT_INVALID_PARM; // Invalid message sync or encoder parameters
    }
    // Release the semaphore to signal that the operation is complete
    tkl_semaphore_post(msg_sync->sem);
    return OPRT_OK; // Return success
}

OPERATE_RET tkl_audio_enc_ipc_func_cb(TKL_IPC_HANDLE handle, UINT8_T *buf, UINT32_T buf_len)
{
    if (s_audio_enc_ipc_cb) {
        s_audio_enc_ipc_cb(buf, buf_len, s_audio_enc_ipc_args);
    }
    return OPRT_OK;
}
