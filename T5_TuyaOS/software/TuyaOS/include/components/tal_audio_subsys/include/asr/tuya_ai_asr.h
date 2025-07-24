/**
 * @file tuya_ai_asr.h
 * @brief 涂鸦语音识别(ASR)模块接口
 * 
 * 提供语音识别相关功能的接口函数
 *
 * @copyright Copyright (c) 涂鸦科技
 *
 */

#ifndef __TUYA_AI_ASR_H__
#define __TUYA_AI_ASR_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "tuya_cloud_types.h"

/**
 * @brief 初始化ASR模块
 *
 * @param VOID_T
 *
 * @return VOID_T
 */
VOID_T tuya_asr_init(VOID_T);

/**
 * @brief 分配ASR使用内存
 *
 * @param[in] buf_len 需要分配的内存大小
 *
 * @return 内存指针，分配失败则返回NULL
 */
void *tuya_asr_malloc(UINT_T buf_len);

/**
 * @brief 发送ASR消息
 *
 * @param[in] msg 消息内容
 * @param[in] len 消息长度
 *
 * @return OPERATE_RET 操作结果，OPRT_OK表示成功
 */
OPERATE_RET tuya_asr_msg(char *msg, int len);

/**
 * @brief 发送ASR事件
 *
 * @param[in] event 事件类型
 *
 * @return OPERATE_RET 操作结果，OPRT_OK表示成功
 */
OPERATE_RET tuya_asr_event(uint8_t event);

#ifdef __cplusplus
}
#endif

#endif /* __TUYA_AI_ASR_H__ */
