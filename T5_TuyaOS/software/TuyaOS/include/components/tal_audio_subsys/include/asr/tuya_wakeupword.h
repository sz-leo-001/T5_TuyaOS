/**
 * @file tuya_wakeupword.h
 * @brief 涂鸦唤醒词模块接口
 * 
 * 提供唤醒词相关功能的接口函数
 *
 * @copyright Copyright (c) 涂鸦科技
 *
 */

#ifndef __TUYA_WAKEUPWORAD_H__
#define __TUYA_WAKEUPWORAD_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "tuya_cloud_types.h"

typedef struct {
    void    *handle;
    void    *priv_data;
} tuya_wakeupword_ctx_t;

typedef struct {
    //! create
    int  (*create)  (tuya_wakeupword_ctx_t *ctx);
    //! detect
    int  (*detect)  (tuya_wakeupword_ctx_t *ctx, uint8_t *data, uint32_t datalen);
    //! reset
    int  (*reset)   (tuya_wakeupword_ctx_t *ctx);
    //! deinit
    int  (*deinit)  (tuya_wakeupword_ctx_t *ctx);
} tuya_wakeupword_cfg_t;


int tuya_wakeupword_default_init(void);     //! 默认启用涂鸦唤醒算法
int tuya_wakeupword_init(tuya_wakeupword_cfg_t *cfg);
int tuya_wakeupword_feed_with_vad(uint8_t *data, uint16_t datalen, uint8_t vadflag);

int tuya_wakeupword_enable(void);
int tuya_wakeupword_disable(void);

int tuya_wakeupword_event(uint8_t event);

#ifdef __cplusplus
}
#endif

#endif /* __TUYA_WAKEUPWORAD_H__ */
