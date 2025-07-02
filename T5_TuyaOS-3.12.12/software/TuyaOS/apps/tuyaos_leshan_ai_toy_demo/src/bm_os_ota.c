/**
* @file bm_os_ota.c
* @author leo brain mind
* @brief ota module is used to 
* @version 0.1
* @date 2025-07-02
*
* @copyright Copyright (c) bm 2025
*
*/

#include "tuya_cloud_types.h"
#include "tuya_iot_com_api.h"

#include "tal_log.h"

INT_T bm_pre_gw_ug_cb(IN CONST FW_UG_S *fw)
{
    TAL_PR_DEBUG("[%s %d]-------------%d,%d,%s,%d,%s\r\n", __func__, __LINE__, fw->tp,fw->type,fw->fw_url,fw->file_size,fw->sw_ver);
    return OPRT_OK;
}

STATIC VOID_T bm_print_firmware_data(IN CONST BYTE_T *data, IN CONST UINT_T len)
{
    UINT_T i = 0;

    if(NULL == data || 0 == len) {
        return;
    }

    for(i = 0; i < len; i++) {
        TAL_PR_DEBUG_RAW("%02X ", data[i]);
        if(0 == ((i+1)%20)) {
            TAL_PR_DEBUG_RAW("\r\n");
        }
    }

    return;
}
STATIC VOID_T bm_update_firmware_version(IN CONST GW_PERMIT_DEV_TP_T tp, IN CONST CHAR_T *version)
{
    GW_ATTACH_ATTR_T attr = {0};

    TAL_PR_DEBUG("-------------------------------------------------------[%s %d]\r\n", __func__, __LINE__);
    TAL_PR_DEBUG("update tp:%d version:%s", tp, version);

    memset((UCHAR_T *)&attr, 0x00, SIZEOF(GW_ATTACH_ATTR_T));
    attr.tp  = tp;
    strncpy(attr.ver, version, SW_VER_LEN);
    tuya_iot_dev_set_attach_attr(tp, &attr);

    return;
}
#define ONE_PACK_LEN     512 

STATIC OPERATE_RET bm_get_attach_fw_data_cb(IN CONST FW_UG_S *fw, IN CONST UINT_T total_len, IN CONST UINT_T offset,
                                          IN CONST BYTE_T *data, IN CONST UINT_T len, OUT UINT_T *remain_len, IN PVOID_T pri_data)
{
    UINT_T pack_cnt = 0, i = 0, send_len = 0;

    TAL_PR_DEBUG("-------------------------------------------------------[%s %d]\r\n", __func__, __LINE__);
    TAL_PR_DEBUG("Rev File Data");
    TAL_PR_DEBUG("Total_len:%d ", total_len);
    TAL_PR_DEBUG("Offset:%d Len:%d", offset, len);

    pack_cnt = len/ONE_PACK_LEN;
    *remain_len = len % ONE_PACK_LEN;

    for (i=0; i<pack_cnt; i++) {
        //bm_print_firmware_data(&data[send_len], ONE_PACK_LEN);
        send_len += ONE_PACK_LEN;
    }

    // last pack
    if (offset + len == total_len) {
        TAL_PR_DEBUG("the last fw pack");

        if ((*remain_len) > 0) {
            //bm_print_firmware_data(&data[send_len], (*remain_len));
            send_len += (*remain_len);
            *remain_len = 0;
        }

        //update version
        bm_update_firmware_version(fw->tp, fw->sw_ver);
    }

    return OPRT_OK;
}
STATIC OPERATE_RET bm_attach_download_result_notify_cb(IN CONST FW_UG_S *fw, IN CONST INT_T download_result, IN PVOID_T pri_data)
{
    TAL_PR_DEBUG("-------------------------------------------------------[%s %d]\r\n", __func__, __LINE__);
    TAL_PR_DEBUG("fw->tp:%d", fw->tp);
    TAL_PR_DEBUG("download result:%d", download_result);

  return OPRT_OK;
}

INT_T bm_dev_rev_attatch_upgrade_info_cb(IN CONST FW_UG_S *fw)
{
    OPERATE_RET rt = OPRT_OK;

    TAL_PR_DEBUG("-------------------------------------------------------[%s %d]\r\n", __func__, __LINE__);
    TAL_PR_DEBUG("fw->tp:%d", fw->tp);
    TAL_PR_DEBUG("fw->fw_url:%s", fw->fw_url);
    TAL_PR_DEBUG("fw->fw_hmac:%s", fw->fw_hmac);
    TAL_PR_DEBUG("fw->sw_ver:%s", fw->sw_ver);
    TAL_PR_DEBUG("fw->file_size:%u", fw->file_size);

    TUYA_CALL_ERR_RETURN(tuya_iot_upgrade_gw(fw, bm_get_attach_fw_data_cb, bm_attach_download_result_notify_cb, NULL));

    return OPRT_OK;
}

