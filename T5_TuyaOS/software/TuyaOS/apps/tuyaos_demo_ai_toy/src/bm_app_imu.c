/**
* @file bm_app_imu.c
* @author leo brain mind
* @brief app imu module with orientation detection, calibration and filtering
* @version 0.1
* @date 2025-07-04
*
* @copyright Copyright (c) bm 2025
*
*/

#include "tkl_gpio.h"
#include "tal_log.h"
#include "tkl_i2c.h"
#include "bm_app_imu.h"
#include "tal_thread.h"
#include "tal_mutex.h"
#include "tuya_device_cfg.h"
#include "tal_semaphore.h"

#define BM_IMU_I2C_NUM_ID                   TUYA_I2C_NUM_1
#define BIT(x)                              ( (x) )
#define BM_GRAVITY_THRESHOLD                500 // 重力阈值，单位mg
#define BM_STANDARD_GRAVITY                 1000
#define IIC_RW_TIMEOUT_MS                   10
#define IIC_RETRY_COUNT                     3
#define BM_APP_IMU_IIC_ADDR                 0x19  // 7位I2C地址
#define LIS3DH_WHO_AM_I                     0x0F
#define LIS3DH_CTRL_REG1                    0x20
#define LIS3DH_ODR_BIT                      BIT(4)
#define LIS3DH_CTRL_REG4                    0x23
#define MEMS_SET                            0x01
#define MEMS_RESET                          0x00
#define LIS3DH_LPEN                         BIT(3)
#define LIS3DH_HR                           BIT(3)
#define LIS3DH_FS                           BIT(4)
#define LIS3DH_OUT_X_L                      0x28
#define LIS3DH_OUT_X_H                      0x29
#define LIS3DH_OUT_Y_L                      0x2A
#define LIS3DH_OUT_Y_H                      0x2B
#define LIS3DH_OUT_Z_L                      0x2C
#define LIS3DH_OUT_Z_H                      0x2D

#define LIS3DH_INT2_THS                     0x36
#define LIS3DH_INT2_CFG                     0x34
#define LIS3DH_INT2_ZHIE_ENABLE             0x20
#define LIS3DH_INT2_ZHIE_DISABLE            0x00
#define LIS3DH_INT2_ZLIE_ENABLE             0x10
#define LIS3DH_INT2_ZLIE_DISABLE            0x00
#define LIS3DH_INT2_YHIE_ENABLE             0x08
#define LIS3DH_INT2_YHIE_DISABLE            0x00
#define LIS3DH_INT2_YLIE_ENABLE             0x04
#define LIS3DH_INT2_YLIE_DISABLE            0x00
#define LIS3DH_INT2_XHIE_ENABLE             0x02
#define LIS3DH_INT2_XHIE_DISABLE            0x00
#define LIS3DH_INT2_XLIE_ENABLE             0x01
#define LIS3DH_INT2_XLIE_DISABLE            0x00
#define LIS3DH_INT_6D                       BIT(6)
#define LIS3DH_I2_INT2_ON_PIN_INT2_ENABLE   0x20
#define LIS3DH_INT_ACTIVE_HIGH              0x00
#define LIS3DH_CTRL_REG6                    0x25

// 传感器安装方向定义
typedef enum {
    ORIENTATION_UNKNOWN = 0,
    ORIENTATION_UP,        // Z轴向上
    ORIENTATION_DOWN,      // Z轴向下
    ORIENTATION_RIGHT,     // X轴向右
    ORIENTATION_LEFT,      // X轴向左
    ORIENTATION_FRONT,     // Y轴向前
    ORIENTATION_BACK       // Y轴向后
} BM_IMU_ORIENTATION_T;

typedef enum {
    LIS3DH_INT_MODE_OR                   =               0x00,
    LIS3DH_INT_MODE_6D_MOVEMENT          =               0x01,
    LIS3DH_INT_MODE_AND                  =               0x02,
    LIS3DH_INT_MODE_6D_POSITION          =               0x03  
} BM_LIS3DH_Int2Mode_t;

STATIC THREAD_HANDLE imu_task_handle;
// 定义互斥锁
STATIC MUTEX_HANDLE i2c_mutex;
STATIC SEM_HANDLE semHandle;
// 零点校准偏移量
STATIC bm_imu_axes_raw_t zero_offset = {0};
// 滤波缓存
STATIC int16_t filter_x = 0, filter_y = 0, filter_z = 0;
// 传感器安装方向
STATIC BM_IMU_ORIENTATION_T imu_orientation = ORIENTATION_UNKNOWN;
// 异常数据计数器
STATIC uint8_t abnormal_data_count = 0;
// 异常数据阈值
#define ABNORMAL_DATA_THRESHOLD 5

/**
 * @brief 从I2C设备读取指定寄存器的值（增强版）
 * @param reg_addr 目标寄存器地址
 * @param data 读取数据的存储指针
 * @param timeout_ticks 超时计数（基于循环次数）
 * @param retry_count 重试次数
 * @return OPERATE_RET 操作结果
 */
STATIC OPERATE_RET read_i2c_register(uint8_t reg_addr, uint8_t *data, uint32_t timeout_ticks, uint8_t retry_count)
{
    OPERATE_RET ret = OPRT_OK;
    // 获取锁
    ret = tal_mutex_lock(i2c_mutex);
    if(ret != OPRT_OK) return ret;

    // 支持多次发送寄存器地址尝试
    for (uint8_t attempt = 0; attempt < retry_count; attempt++) {
        // 发送寄存器地址
        ret = tkl_i2c_master_send(BM_IMU_I2C_NUM_ID, BM_APP_IMU_IIC_ADDR, &reg_addr, 1, TRUE);
        if (ret == OPRT_OK) break;
        
        TAL_PR_WARN("Send reg addr attempt %d failed, err: %d", attempt+1, ret);
        tkl_system_sleep(1); // 短暂延时后重试
    }
    
    if (ret != OPRT_OK) {
        TAL_PR_ERR("Failed to send register address after %d attempts", retry_count);
        tal_mutex_unlock(i2c_mutex);
        return ret;
    }
    
    // 读取数据（带超时检测）
    uint32_t tick_count = 0;
    while (tick_count++ < timeout_ticks) {
        ret = tkl_i2c_master_receive(BM_IMU_I2C_NUM_ID, BM_APP_IMU_IIC_ADDR, data, 1, FALSE);
        if (ret == OPRT_OK) {
            tal_mutex_unlock(i2c_mutex);
            return ret;
        }
        TAL_PR_DEBUG("Read data attempt failed, err: %d", ret);
        tkl_system_sleep(1); // 避免CPU空转
    }
    
    TAL_PR_ERR("Read data timeout after %d ticks", timeout_ticks);
    tal_mutex_unlock(i2c_mutex);
    return OPRT_TIMEOUT;
}

/**
 * @brief 向I2C设备写入数据到指定寄存器（增强版）
 * @param reg_addr 目标寄存器地址
 * @param data 要写入的数据
 * @param retry_count 重试次数
 * @return OPERATE_RET 操作结果
 */
STATIC OPERATE_RET write_i2c_register(uint8_t reg_addr, uint8_t data, uint8_t retry_count)
{
    OPERATE_RET ret = OPRT_OK;
    uint8_t write_buf[2] = {reg_addr, data};
    ret = tal_mutex_lock(i2c_mutex);
    if(ret != OPRT_OK) return ret;

    for (uint8_t attempt = 0; attempt < retry_count; attempt++) {
        // 发送寄存器地址和数据
        ret = tkl_i2c_master_send(BM_IMU_I2C_NUM_ID, BM_APP_IMU_IIC_ADDR, write_buf, 2, FALSE);
        if (ret == OPRT_OK) {
            tal_mutex_unlock(i2c_mutex);
            return ret;
        }
        
        TAL_PR_WARN("Write attempt %d failed, err: %d", attempt+1, ret);
        tkl_system_sleep(1); // 失败后延时重试
    }
    tal_mutex_unlock(i2c_mutex);
    TAL_PR_ERR("Write register failed after %d attempts, err: %d", retry_count, ret);
    return ret;
}

STATIC INT_T bm_imu_set_axis(uint8_t axis)
{
    uint8_t value;
    OPERATE_RET rt = OPRT_OK;

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_CTRL_REG1, &value, 1, 1));
    value &= 0xF8;
    value |= (0x07 & axis);
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_CTRL_REG1, value, 1));

    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    return OPRT_OK;
}

STATIC INT_T bm_imu_set_full_scale(BM_IMU_FULL_SCALE_T fs)
{
    uint8_t value;
    OPERATE_RET rt = OPRT_OK;

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_CTRL_REG4, &value, 1, 1));

    value &= 0xCF;    
    value |= (fs << LIS3DH_FS);
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_CTRL_REG4, value, 1));

    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    return OPRT_OK;
}

STATIC INT_T bm_imu_set_mode(BM_IMU_MODE_T md)
{
    uint8_t value;
    uint8_t value2;
    static uint8_t ODR_old_value;
    OPERATE_RET rt = OPRT_OK;

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_CTRL_REG1, &value, 1, 1));
    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_CTRL_REG4, &value2, 1, 1));


    if((value & 0xF0)==0) 
    value = value | (ODR_old_value & 0xF0); //if it comes from POWERDOWN  

    switch(md) {
    case BM_IMU_POWER_DOWN:
    ODR_old_value = value;
    value &= 0x0F;
    break;

    case BM_IMU_NORMAL:
    value &= 0xF7;
    value |= (MEMS_RESET<<LIS3DH_LPEN);
    value2 &= 0xF7;
    value2 |= (MEMS_SET<<LIS3DH_HR);   //set HighResolution_BIT
    break;

    case BM_IMU_LOW_POWER:        
    value &= 0xF7;
    value |=  (MEMS_SET<<LIS3DH_LPEN);
    value2 &= 0xF7;
    value2 |= (MEMS_RESET<<LIS3DH_HR); //reset HighResolution_BIT
    break;

    default:
    return OPRT_INVALID_PARM;
    }
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);

    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_CTRL_REG1, value, 1));
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_CTRL_REG4, value2, 1));

    return OPRT_OK;
}

STATIC INT_T bm_imu_set_odr(BM_IMU_ODR_T ov)
{
    uint8_t value;
    OPERATE_RET rt = OPRT_OK;

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_CTRL_REG1, &value, 1, 1));
    value &= 0x0F;
    value |= ov << LIS3DH_ODR_BIT;
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_CTRL_REG1, value, 1));

    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    return OPRT_OK;
}

/*STATIC INT_T bm_imu_set_int2()
{
    uint8_t value;
    OPERATE_RET rt = OPRT_OK;

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_CTRL_REG6, &value, 1, 1));
    value &= 0x00; 
    value |= LIS3DH_I2_INT2_ON_PIN_INT2_ENABLE | LIS3DH_INT_ACTIVE_HIGH;
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_CTRL_REG6, value, 1));

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_INT2_CFG, &value, 1, 1));
    value &= 0x3F; 
    value |= (LIS3DH_INT_MODE_6D_POSITION << LIS3DH_INT_6D);
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_INT2_CFG, value, 1));

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_INT2_CFG, &value, 1, 1));
    value &= 0x40; 
    value |= LIS3DH_INT2_ZHIE_ENABLE | LIS3DH_INT2_ZLIE_ENABLE | LIS3DH_INT2_YHIE_ENABLE | LIS3DH_INT2_YLIE_ENABLE |
             LIS3DH_INT2_XHIE_ENABLE | LIS3DH_INT2_XLIE_ENABLE;
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_INT2_CFG, value, 1));
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);

    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_INT2_THS, 0x16, 1));
    TUYA_CALL_ERR_RETURN(write_i2c_register(0x37, 0, 1));


    return OPRT_OK;
}*/



STATIC INT_T bm_imu_set_int2()
{
    uint8_t value;
    uint8_t ctrl2_val;
    OPERATE_RET rt = OPRT_OK;

    // 1. 配置CTRL_REG6：INT2中断映射+高电平有效
    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_CTRL_REG6, &value, 1, IIC_RETRY_COUNT));
    value &= ~(0x3F); 
    value |= LIS3DH_I2_INT2_ON_PIN_INT2_ENABLE | LIS3DH_INT_ACTIVE_HIGH;
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_CTRL_REG6, value, IIC_RETRY_COUNT));

    // 2. 配置INT2_CFG：OR模式（任一轴触发）
    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_INT2_CFG, &value, 1, IIC_RETRY_COUNT));
    value &= ~(0xC0); 
    value |= (LIS3DH_INT_MODE_OR << 6);  // OR模式
    tkl_system_sleep(IIC_RW_TIMEOUT_MS * 2);
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_INT2_CFG, value, IIC_RETRY_COUNT));

    // 3. 配置INT2_CFG：启用X/Y/Z轴高加速度中断
    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_INT2_CFG, &value, 1, IIC_RETRY_COUNT));
    value &= ~(0x3F); 
    value |= LIS3DH_INT2_ZHIE_ENABLE | LIS3DH_INT2_YHIE_ENABLE | LIS3DH_INT2_XHIE_ENABLE;
    tkl_system_sleep(IIC_RW_TIMEOUT_MS * 2);
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_INT2_CFG, value, IIC_RETRY_COUNT));

    // 4. 降低阈值至320mg（提高灵敏度）
    TUYA_CALL_ERR_RETURN(write_i2c_register(LIS3DH_INT2_THS, 0x14, IIC_RETRY_COUNT));  // 20×16mg=320mg
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);

    // 5. 缩短持续时间至2.5ms
    TUYA_CALL_ERR_RETURN(write_i2c_register(0x37, 0x01, IIC_RETRY_COUNT));  // 1×2.5ms=2.5ms
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);

    // 6. 调整高通滤波器（允许更多动态信号）
#if 1
    TUYA_CALL_ERR_RETURN(read_i2c_register(0x21, &ctrl2_val, 1, IIC_RETRY_COUNT));
    ctrl2_val &= 0x0F;  
    ctrl2_val |= (0x00 << 6);  // HPM=00（正常模式）
    ctrl2_val |= (0x01 << 4);  // HPCF=01（截止频率=400/36≈11.1Hz）
    ctrl2_val |= (0x01 << 1);  // HP_IA2=1（中断滤波）
    TUYA_CALL_ERR_RETURN(write_i2c_register(0x21, ctrl2_val, IIC_RETRY_COUNT));
    tkl_system_sleep(50);  // 稳定时间
#endif

    uint8_t ctrl5_val;
    TUYA_CALL_ERR_RETURN(read_i2c_register(0x24, &ctrl5_val, 1, IIC_RETRY_COUNT));
    ctrl5_val |= (1 << 2);  // LIR_INT2=1（锁存INT2中断）
    TUYA_CALL_ERR_RETURN(write_i2c_register(0x24, ctrl5_val, IIC_RETRY_COUNT));
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);

    return OPRT_OK;
}






/**
 * @brief 软复位LIS3DH传感器
 * @return OPERATE_RET 操作结果
 */
INT_T bm_imu_soft_reset(void)
{
    OPERATE_RET rt = OPRT_OK;
    uint8_t value;
    
    TAL_PR_INFO("Soft resetting IMU sensor");
    
    // 写入软复位命令（CTRL_REG1的bit7）
    rt = read_i2c_register(LIS3DH_CTRL_REG1, &value, 1, 1);
    if(rt != OPRT_OK) return rt;
    
    value |= BIT(7); // 置位软复位位
    rt = write_i2c_register(LIS3DH_CTRL_REG1, value, IIC_RETRY_COUNT);
    if(rt != OPRT_OK) return rt;
    
    // 等待复位完成（典型值5ms）
    tkl_system_sleep(IIC_RW_TIMEOUT_MS);
    
    // 清除软复位位
    value &= ~BIT(7);
    return write_i2c_register(LIS3DH_CTRL_REG1, value, IIC_RETRY_COUNT);
}

/**
 * @brief 一阶低通滤波
 * @param new_val 新数据
 * @param old_val 旧数据
 * @param alpha 滤波系数(0-1)
 * @return 滤波后数据
 */
STATIC int16_t low_pass_filter(int16_t new_val, int16_t old_val, float alpha)
{
    return (int16_t)(old_val + alpha * (new_val - old_val));
}

/**
 * @brief 检测数据是否异常
 * @param data 数据
 * @return TRUE/FALSE
 */
STATIC BOOL_T bm_imu_is_data_abnormal(bm_imu_axes_raw_t* data)
{
    // 异常数据特征：全零值、极值、三轴数据完全相同
    if ((data->AXIS_X == 0 && data->AXIS_Y == 0 && data->AXIS_Z == 0) ||
        (data->AXIS_X == 0x7FFF && data->AXIS_Y == 0x7FFF && data->AXIS_Z == 0x7FFF) ||
        (data->AXIS_X == 0x8000 && data->AXIS_Y == 0x8000 && data->AXIS_Z == 0x8000) ||
        (data->AXIS_X == data->AXIS_Y && data->AXIS_Y == data->AXIS_Z)) {
        return TRUE;
    }
    return FALSE;
}

STATIC INT_T bm_imu_get_acc_axes_raw(bm_imu_axes_raw_t* buff)
{
    int16_t value;
    OPERATE_RET rt = OPRT_OK;
    uint8_t *valueL = (uint8_t *)(&value);
    uint8_t *valueH = ((uint8_t *)(&value)+1);
    bm_imu_axes_raw_t temp_data;

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_OUT_X_L, valueL, 1, 1));
    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_OUT_X_H, valueH, 1, 1));  
    temp_data.AXIS_X = value;

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_OUT_Y_L, valueL, 1, 1));
    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_OUT_Y_H, valueH, 1, 1));  
    temp_data.AXIS_Y = value;

    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_OUT_Z_L, valueL, 1, 1));
    TUYA_CALL_ERR_RETURN(read_i2c_register(LIS3DH_OUT_Z_H, valueH, 1, 1)); 
    temp_data.AXIS_Z = value;
    
    // 应用零点校准
    temp_data.AXIS_X -= zero_offset.AXIS_X;
    temp_data.AXIS_Y -= zero_offset.AXIS_Y;
    temp_data.AXIS_Z -= zero_offset.AXIS_Z;

    // 低通滤波
    filter_x = low_pass_filter(temp_data.AXIS_X, filter_x, 0.3f);
    filter_y = low_pass_filter(temp_data.AXIS_Y, filter_y, 0.3f);
    filter_z = low_pass_filter(temp_data.AXIS_Z, filter_z, 0.3f);
    
    buff->AXIS_X = filter_x;
    buff->AXIS_Y = filter_y;
    buff->AXIS_Z = filter_z;
    
    TAL_PR_DEBUG("Calibrated Raw values: X=0x%04X(%d), Y=0x%04X(%d), Z=0x%04X(%d)",
                 buff->AXIS_X, buff->AXIS_X, buff->AXIS_Y, buff->AXIS_Y, buff->AXIS_Z, buff->AXIS_Z);

    // 异常数据检测
    if (bm_imu_is_data_abnormal(buff)) {
        TAL_PR_WARN("Abnormal data detected: X=0x%04X, Y=0x%04X, Z=0x%04X",
                   buff->AXIS_X, buff->AXIS_Y, buff->AXIS_Z);
        if (++abnormal_data_count >= ABNORMAL_DATA_THRESHOLD) {
            TAL_PR_ERR("Continuous abnormal data, resetting sensor");
            bm_imu_soft_reset();
            abnormal_data_count = 0;
        }
        return OPRT_COM_ERROR;
    } else {
        abnormal_data_count = 0;
    }

    return OPRT_OK;
}

/**
 * @brief 执行IMU零点校准
 * @param samples 校准采样点数
 * @return OPERATE_RET 操作结果
 */
STATIC INT_T bm_imu_zero_calibration(uint16_t samples)
{
    bm_imu_axes_raw_t temp;
    OPERATE_RET rt = OPRT_OK;
    int32_t x_sum = 0, y_sum = 0, z_sum = 0;
    
    TAL_PR_INFO("Starting IMU zero calibration, samples=%d", samples);
    
    // 采集多点数据求平均
    for (uint16_t i = 0; i < samples; i++) {
        rt = bm_imu_get_acc_axes_raw(&temp);
        if (rt != OPRT_OK) {
            TAL_PR_ERR("Calibration data read failed, err=%d", rt);
            return rt;
        }
        x_sum += temp.AXIS_X;
        y_sum += temp.AXIS_Y;
        z_sum += temp.AXIS_Z;
        tkl_system_sleep(10); // 间隔采样
    }
    
    // 计算平均偏移量
    zero_offset.AXIS_X = (int16_t)(x_sum / samples);
    zero_offset.AXIS_Y = (int16_t)(y_sum / samples);
    zero_offset.AXIS_Z = (int16_t)(z_sum / samples);
    
    TAL_PR_INFO("Calibration complete, offset: X=%d, Y=%d, Z=%d",
               zero_offset.AXIS_X, zero_offset.AXIS_Y, zero_offset.AXIS_Z);
    return OPRT_OK;
}

/**
 * @brief 检测传感器安装方向
 * @return BM_IMU_ORIENTATION_T 安装方向
 */
STATIC BM_IMU_ORIENTATION_T bm_imu_detect_orientation(void)
{
    bm_imu_axes_raw_t data;
    OPERATE_RET rt = OPRT_OK;
    int32_t x_mg, y_mg, z_mg;
    BM_IMU_ORIENTATION_T orientation = ORIENTATION_UNKNOWN;
    
    rt = bm_imu_get_acc_axes_raw(&data);
    if (rt != OPRT_OK) return orientation;
    
    // 转换为工程单位
    x_mg = (INT32_T)((INT64_T)data.AXIS_X * 4000 >> 16);
    y_mg = (INT32_T)((INT64_T)data.AXIS_Y * 4000 >> 16);
    z_mg = (INT32_T)((INT64_T)data.AXIS_Z * 4000 >> 16);
    
    // 方向检测逻辑
    if (abs(z_mg - BM_STANDARD_GRAVITY) < BM_GRAVITY_THRESHOLD) {
        orientation = ORIENTATION_UP;    // Z轴向上
    } else if (abs(z_mg + BM_STANDARD_GRAVITY) < BM_GRAVITY_THRESHOLD) {
        orientation = ORIENTATION_DOWN;  // Z轴向下
    } else if (abs(x_mg - BM_STANDARD_GRAVITY) < BM_GRAVITY_THRESHOLD) {
        orientation = ORIENTATION_RIGHT; // X轴向右
    } else if (abs(x_mg + BM_STANDARD_GRAVITY) < BM_GRAVITY_THRESHOLD) {
        orientation = ORIENTATION_LEFT;  // X轴向左
    } else if (abs(y_mg - BM_STANDARD_GRAVITY) < BM_GRAVITY_THRESHOLD) {
        orientation = ORIENTATION_FRONT; // Y轴向前
    } else if (abs(y_mg + BM_STANDARD_GRAVITY) < BM_GRAVITY_THRESHOLD) {
        orientation = ORIENTATION_BACK;  // Y轴向后
    }
    
    if (orientation != ORIENTATION_UNKNOWN) {
        TAL_PR_INFO("Detected orientation: 0x%02X (x=%d, y=%d, z=%d)", 
                   orientation, x_mg, y_mg, z_mg);
    }
    return orientation;
}

/**
 * @brief 根据安装方向校正数据
 * @param data 原始数据
 * @param orientation 安装方向
 * @return 校正后数据
 */
STATIC void bm_imu_correct_data_by_orientation(bm_imu_axes_raw_t* data, BM_IMU_ORIENTATION_T orientation)
{
    if (orientation == ORIENTATION_UNKNOWN) return;
    
    int16_t temp_x = data->AXIS_X;
    int16_t temp_y = data->AXIS_Y;
    int16_t temp_z = data->AXIS_Z;
    
    switch (orientation) {
        case ORIENTATION_DOWN:
            data->AXIS_Z = -temp_z;
            break;
        case ORIENTATION_RIGHT:
            data->AXIS_X = -temp_x;
            break;
        case ORIENTATION_LEFT:
            data->AXIS_X = -temp_x;
            data->AXIS_Z = -temp_z;
            break;
        case ORIENTATION_FRONT:
            data->AXIS_Y = -temp_y;
            break;
        case ORIENTATION_BACK:
            data->AXIS_Y = -temp_y;
            data->AXIS_Z = -temp_z;
            break;
        case ORIENTATION_UP:
        default:
            // 无需校正
            break;
    }
}

STATIC VOID_T bm_imu_task(VOID_T *args)
{
    bm_imu_axes_raw_t data;
    OPERATE_RET rt = OPRT_OK;
    uint32_t sample_interval = 2; // 400Hz对应2.5ms，取2ms
    static BOOL_T is_calibrated = FALSE;
    static uint32_t orientation_detect_count = 0;
    
    TAL_PR_INFO("IMU task started");
    
    // 首次运行时进行零点校准
    if (!is_calibrated) {
        if (bm_imu_zero_calibration(100) == OPRT_OK) {
            is_calibrated = TRUE;
            TAL_PR_DEBUG("[%s %d]+++++++++++++Zero calibration success",__func__, __LINE__);
        } else {
            TAL_PR_DEBUG("[%s %d]+++++++++++++Zero calibration failed",__func__, __LINE__);
        }
    }
    
    while(1) {
        if (tkl_semaphore_wait(semHandle, 0xffffffff) != OPRT_OK) {
            continue;
        }
        TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
        TUYA_CALL_ERR_LOG(tkl_gpio_irq_disable(BM_IMU_IRQ));
        // 读取数据
        rt = bm_imu_get_acc_axes_raw(&data);
        if (rt == OPRT_OK) {
            // 定期检测安装方向（每100次采样检测一次）
            if (orientation_detect_count++ >= 100) {
                orientation_detect_count = 0;
                BM_IMU_ORIENTATION_T new_orientation = bm_imu_detect_orientation();
                if (new_orientation != ORIENTATION_UNKNOWN) {
                    imu_orientation = new_orientation;
                    bm_imu_correct_data_by_orientation(&data, imu_orientation);
                }
            } else {
                // 应用当前方向校正
                bm_imu_correct_data_by_orientation(&data, imu_orientation);
            }
            
            // 转换为工程单位
            int32_t x_mg = (INT32_T)((INT64_T)data.AXIS_X * 4000 >> 16);
            int32_t y_mg = (INT32_T)((INT64_T)data.AXIS_Y * 4000 >> 16);
            int32_t z_mg = (INT32_T)((INT64_T)data.AXIS_Z * 4000 >> 16);
            
            TAL_PR_DEBUG("[%s %d] accel:[%dmg,%dmg,%dmg], orientation:0x%02X", 
                       __func__, __LINE__, x_mg, y_mg, z_mg, imu_orientation);
            if (orientation_detect_count % 2 == 0)
                ty_ai_toy_alert(TOY_ALART_TYPE_BM_SHAKE1, TRUE);
            else
                ty_ai_toy_alert(TOY_ALART_TYPE_BM_SHAKE2, TRUE);
            tkl_system_sleep(1000);
        } else {
            TAL_PR_ERR("Read IMU data failed, err: %d", rt);
        }

        TUYA_CALL_ERR_LOG(tkl_gpio_irq_enable(BM_IMU_IRQ));
    }
}

VOID bm_imu_irq_fun(VOID *args)
{
    tal_semaphore_post(semHandle);
}

INT_T bm_app_imu_init()
{
    OPERATE_RET rt = OPRT_OK;
    uint8_t data = 0;

    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    // 创建I2C访问互斥锁
    rt = tal_mutex_create_init(&i2c_mutex);
    if(rt != OPRT_OK) {
        TAL_PR_ERR("Create I2C mutex failed, err=%d", rt);
        return rt;
    }

    rt = tal_semaphore_create_init(&semHandle, 0,1);
    if(rt != OPRT_OK) {
        TAL_PR_ERR("Create I2C semhandle failed, err=%d", rt);
        TUYA_CALL_ERR_LOG(tal_mutex_release(i2c_mutex));
        return rt;
    }

    TUYA_GPIO_BASE_CFG_T gpio_cfg;
    gpio_cfg.mode = TUYA_GPIO_PULLDOWN;
    gpio_cfg.direct = TUYA_GPIO_INPUT;
    gpio_cfg.level = TUYA_GPIO_LEVEL_LOW;
    rt = tal_gpio_init(BM_IMU_IRQ, &gpio_cfg);
    if(OPRT_OK != rt) {
        TAL_PR_ERR("tal_gpio_init err:%d",rt);
        TUYA_CALL_ERR_LOG(tal_mutex_release(i2c_mutex));
        TUYA_CALL_ERR_LOG(tal_semaphore_release(semHandle));
        return rt;
    }

    TUYA_GPIO_IRQ_T irq_cfg;
    irq_cfg.mode = TUYA_GPIO_IRQ_RISE;
    irq_cfg.cb = bm_imu_irq_fun;
    rt = tal_gpio_irq_init(BM_IMU_IRQ, &irq_cfg);
    if(OPRT_OK != rt) {
        TAL_PR_ERR("tal_gpio_irq_init err:%d",rt);
        TUYA_CALL_ERR_LOG(tal_mutex_release(i2c_mutex));
        TUYA_CALL_ERR_LOG(tal_semaphore_release(semHandle));
        return rt;
    }
    TUYA_CALL_ERR_LOG(tkl_gpio_irq_enable(BM_IMU_IRQ));

    // I2C配置
    TUYA_IIC_BASE_CFG_T sg_i2c_cfg = {
        .addr_width = TUYA_IIC_ADDRESS_7BIT,
        .role = TUYA_IIC_MODE_MASTER,
        .speed = TUYA_IIC_BUS_SPEED_100K // 降低速率提高稳定性
    };

    // 配置I2C引脚
    tkl_io_pinmux_config(BM_IMU_IIC_SCL, TUYA_IIC1_SCL);
    tkl_io_pinmux_config(BM_IMU_IIC_SDA, TUYA_IIC1_SDA);
    
    // 初始化I2C
    rt = tkl_i2c_init(BM_IMU_I2C_NUM_ID, &sg_i2c_cfg);
    if (rt != OPRT_OK) {
        TAL_PR_ERR("I2C initialization failed, err: %d", rt);
        TUYA_CALL_ERR_LOG(tal_mutex_release(i2c_mutex));
        TUYA_CALL_ERR_LOG(tal_semaphore_release(semHandle));
        return rt;
    }

    // 验证设备ID
    rt = read_i2c_register(LIS3DH_WHO_AM_I, &data, IIC_RW_TIMEOUT_MS, IIC_RETRY_COUNT);
    if (rt != OPRT_OK || data != 0x33) {
        TAL_PR_ERR("I2C read failed, err: %d,%d", rt, data);
        goto EXIT;
    }
    TAL_PR_DEBUG("[%s %d]+++++++++++++++++ID:0x%x",__func__, __LINE__, data);

    // 配置工作模式
    rt = bm_imu_set_mode(BM_IMU_NORMAL);
    if (rt != OPRT_OK) {
        TAL_PR_ERR("bm_imu_set_mode failed, err: %d", rt);
        goto EXIT;
    }

    // 优化配置顺序
    // 1. 配置轴使能
    rt = bm_imu_set_axis(BM_IMU_X_ENABLE | BM_IMU_Y_ENABLE | BM_IMU_Z_ENABLE);
    if (rt != OPRT_OK) {
        TAL_PR_ERR("bm_imu_set_axis failed, err: %d", rt);
        goto EXIT;
    }
    
    // 2. 配置量程
    rt = bm_imu_set_full_scale(BM_IMU_FULLSCALE_2);
    if (rt != OPRT_OK) {
        TAL_PR_ERR("bm_imu_set_full_scale failed, err: %d", rt);
        goto EXIT;
    }
    
    // 3. 配置数据输出速率
    rt = bm_imu_set_odr(BM_IMU_ODR_400HZ);
    if (rt != OPRT_OK) {
        TAL_PR_ERR("bm_imu_set_odr failed, err: %d", rt);
        goto EXIT;
    }

    rt = bm_imu_set_int2();
    if (rt != OPRT_OK) {
        TAL_PR_ERR("bm_imu_set_int2 failed, err: %d", rt);
        goto EXIT;
    }

    // 创建数据采集线程
    THREAD_CFG_T thread_cfg = {
        .thrdname = "imu_task",
        .priority = THREAD_PRIO_6,
        .stackDepth = 2048
    };
    rt = tal_thread_create_and_start(&imu_task_handle, NULL, NULL, bm_imu_task, NULL, &thread_cfg);
    if (rt != OPRT_OK) {
        TAL_PR_ERR("tal_thread_create_and_start failed, err: %d", rt);
        goto EXIT;
    }
    TAL_PR_DEBUG("[%s %d]+++++++++++++init imu end",__func__, __LINE__);

    return OPRT_OK;

EXIT:
    TUYA_CALL_ERR_LOG(tal_mutex_release(i2c_mutex));
    TUYA_CALL_ERR_LOG(tal_semaphore_release(semHandle));
    TUYA_CALL_ERR_LOG(tkl_i2c_deinit(BM_IMU_I2C_NUM_ID));
    return rt;
}


void bm_app_imu_deinit(void)
{
    OPERATE_RET rt = OPRT_OK;
    TUYA_CALL_ERR_LOG(tal_thread_delete(imu_task_handle));
    TUYA_CALL_ERR_LOG(tkl_i2c_deinit(BM_IMU_I2C_NUM_ID));
    TUYA_CALL_ERR_LOG(tal_mutex_release(i2c_mutex));
    TUYA_CALL_ERR_LOG(tal_semaphore_release(semHandle));
    return;
}

