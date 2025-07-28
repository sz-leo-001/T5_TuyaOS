/**
 * @file bm app imu.h
* @author leo brain mind
* @brief app radar module is used to 
* @version 0.1
* @date 2025-07-04
*
* @copyright Copyright (c) bm 2025
*
*/


#ifndef __BM_APP_IMU_H__
#define __BM_APP_IMU_H__

#include "tuya_cloud_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {  
    BM_IMU_ODR_1HZ = 0x01,		
    BM_IMU_ODR_10HZ = 0x02,
    BM_IMU_ODR_25HZ = 0x03,
    BM_IMU_ODR_50HZ = 0x04,
    BM_IMU_ODR_100HZ = 0x05,	
    BM_IMU_ODR_200HZ = 0x06,
    BM_IMU_ODR_400HZ = 0x07,
    BM_IMU_ODR_1620HZ_LP = 0x08,
    BM_IMU_ODR_1344HZ_NP_5367HZ_LP = 0x09	
} BM_IMU_ODR_T;

typedef enum {
    BM_IMU_POWER_DOWN = 0x00,
    BM_IMU_LOW_POWER = 0x01,
    BM_IMU_NORMAL = 0x02
} BM_IMU_MODE_T;

typedef enum {
    BM_IMU_FULLSCALE_2 = 0x00,
    BM_IMU_FULLSCALE_4 = 0x01,
    BM_IMU_FULLSCALE_8 = 0x02,
    BM_IMU_FULLSCALE_16 = 0x03
} BM_IMU_FULL_SCALE_T;

typedef enum {
    BM_IMU_X_ENABLE = 0x01,
    BM_IMU_X_DISABLE = 0x00,
    BM_IMU_Y_ENABLE = 0x02,
    BM_IMU_Y_DISABLE = 0x00,
    BM_IMU_Z_ENABLE = 0x04,
    BM_IMU_Z_DISABLE = 0x00
} BM_IMU_AXI_SENABLE_T;

typedef struct {
  int16_t AXIS_X;
  int16_t AXIS_Y;
  int16_t AXIS_Z;
} bm_imu_axes_raw_t;

INT_T bm_app_imu_init();
void bm_app_imu_deinit(void);
INT_T bm_imu_soft_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __BM_APP_IMU_H__ */
