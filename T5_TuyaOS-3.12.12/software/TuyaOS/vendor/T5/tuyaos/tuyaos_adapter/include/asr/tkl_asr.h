/**
* @file tkl_ipc.h
* @brief Common process - adapter the inter-processor communication api
* @version 0.1
* @date 2021-08-18
*
* @copyright Copyright 2021-2030 Tuya Inc. All Rights Reserved.
*
*/
#ifndef __TKL_ASR_H__
#define __TKL_ASR_H__


#include "tuya_cloud_types.h"


#ifdef __cplusplus
extern "C" {
#endif


typedef VOID_T (*TKL_IPC_EVENT_CB)(VOID *buf, UINT_T len, VOID *args);


OPERATE_RET tkl_asr_init(TKL_IPC_EVENT_CB cb, void *args);

OPERATE_RET tkl_asr_send(const UINT8_T *buf, UINT32_T buf_len);


#ifdef __cplusplus
}
#endif

#endif
