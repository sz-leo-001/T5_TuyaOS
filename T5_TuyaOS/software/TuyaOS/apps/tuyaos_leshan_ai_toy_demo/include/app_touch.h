/**
 * @file app_touch.h
 * @author www.tuya.com
 * @brief app_touch module is used to 
 * @version 0.1
 * @date 2022-10-28
 *
 * @copyright Copyright (c) tuya.inc 2022
 *
 */

#ifndef __APP_TOUCH_H__
#define __APP_TOUCH_H__

#include "tuya_cloud_types.h"

#ifdef __cplusplus
extern "C" {
#endif


/***********************************************************
************************macro define************************
***********************************************************/


/***********************************************************
***********************typedef define***********************
***********************************************************/


/***********************************************************
********************function declaration********************
***********************************************************/
#define TOUCH_CFG_PIN  TUYA_GPIO_NUM_42
/**
 * @brief touch gpio init, creat key thread
 *
 * @param[in] pin_id: key pin id
 * 
 * @return none
 */
VOID_T app_touch_init(void);
VOID_T app_touch_deinit(void);
#ifdef __cplusplus
}
#endif

#endif /* __APP_TOUCH_H__ */
