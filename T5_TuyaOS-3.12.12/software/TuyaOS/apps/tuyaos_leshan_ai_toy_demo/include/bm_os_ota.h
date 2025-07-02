/**
 * @file bm_os_ota.h
* @author leo brain mind
* @brief app voice module is used to 
* @version 0.1
* @date 2025-07-02
*
* @copyright Copyright (c) bm 2025
*
*/


#ifndef __BM_OS_OTA_H__
#define __BM_OS_OTA_H__

#include "tuya_cloud_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BM_ATTACH_FIRMWARE_VER                          "1.0.0"

GW_ATTACH_ATTR_T attach_arr[] = {
    {
        .tp = DEV_ATTACH_MOD_1,
        .ver = BM_ATTACH_FIRMWARE_VER,
    },
    {
        .tp = DEV_ATTACH_MOD_2,
        .ver = BM_ATTACH_FIRMWARE_VER,
    },
};

INT_T bm_pre_gw_ug_cb(IN CONST FW_UG_S *fw);
INT_T bm_dev_rev_attatch_upgrade_info_cb(IN CONST FW_UG_S *fw);


#ifdef __cplusplus
}
#endif

#endif /* __BM_OS_OTA_H__ */