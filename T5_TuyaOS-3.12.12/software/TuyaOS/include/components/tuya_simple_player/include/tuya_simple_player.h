/**
 * @file tuya_simple_player.h
 * @author baijue.huang@tuya.com
 * @brief tuya simple player
 * @version 0.1
 * @date 2025-3-10
 * 
 * @copyright Copyright (c) 2022
 * 
 */

#ifndef __TUYA_SIMPLE_PLAYER_H__
#define __TUYA_SIMPLE_PLAYER_H__

/***********************************************************************
 ** INCLUDE                                                           **
 **********************************************************************/
#include "tuya_cloud_types.h"
#include "tuya_cloud_com_defs.h"

#ifdef __cplusplus
extern "C" {
#endif

/***********************************************************************
 ** CONSTANT ( MACRO AND ENUM )                                       **
 **********************************************************************/

/***********************************************************************
 ** STRUCT                                                            **
 **********************************************************************/

typedef VOID  *TUYA_SIMPLE_PLAYBACK_T;

typedef struct tuya_simple_playback_params {
    INT_T     rate;
    INT_T     channels;
    INT_T     bits;
} TUYA_SIMPLE_PLAYBACK_PARAMS_S;

typedef struct tuya_simple_playback_ops {
    OPERATE_RET (*open)(TUYA_SIMPLE_PLAYBACK_T *handle, TUYA_SIMPLE_PLAYBACK_PARAMS_S *params, CHAR_T *device);
    OPERATE_RET (*close)(TUYA_SIMPLE_PLAYBACK_T handle);
    INT_T       (*write)(TUYA_SIMPLE_PLAYBACK_T handle, CHAR_T *buffer, INT_T size);
    OPERATE_RET (*drain)(TUYA_SIMPLE_PLAYBACK_T handle);
    OPERATE_RET (*drop)(TUYA_SIMPLE_PLAYBACK_T handle);
    INT_T       (*get_avail_bytes)(TUYA_SIMPLE_PLAYBACK_T handle);
    INT64_T     (*get_latency)(TUYA_SIMPLE_PLAYBACK_T handle);
    OPERATE_RET (*set_volume)(TUYA_SIMPLE_PLAYBACK_T handle, INT_T vol);
    INT_T       (*get_volume)(TUYA_SIMPLE_PLAYBACK_T handle);
} TUYA_SIMPLE_PLAYBACK_OPS_S;

/***********************************************************************
 ** VARIABLE                                                          **
 **********************************************************************/

/***********************************************************************
 ** FUNCTON                                                           **
 **********************************************************************/

OPERATE_RET tuya_simple_player_init(VOID);
OPERATE_RET tuya_simple_player_deinit(VOID);

OPERATE_RET tuya_simple_player_set_volume(INT_T vol);
INT_T tuya_simple_player_get_volume(VOID);

//该接口需要在tuya_simple_player_init之前进行调用，否则有问题
OPERATE_RET tuya_simple_player_set_playback_ops(TUYA_SIMPLE_PLAYBACK_OPS_S *ops);

#ifdef __cplusplus
}
#endif

#endif /* !__TUYA_SIMPLE_PLAYER_H__ */