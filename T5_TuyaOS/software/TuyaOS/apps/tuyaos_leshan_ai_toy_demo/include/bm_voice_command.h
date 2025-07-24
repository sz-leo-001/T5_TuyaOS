/**
 * @file bm_voice_command.h
* @author leo brain mind
* @brief voice command module is used to 
* @version 0.1
* @date 2025-07-10
*
* @copyright Copyright (c) bm 2025
*
*/


#ifndef __BM_VOICE_COMMAND_H__
#define __BM_VOICE_COMMAND_H__

#include "tuya_cloud_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BM_MATCHER_BUF_LEN                      33          //汉字3个字节，必须3的倍数
#define BM_MAX_COMMAND_LEN                      12          //根据最大指令数改动
// 定义指令类型枚举
typedef enum {
    CMD_VOICE_UP,
    CMD_VOICE_DOWN,
    CMD_VOICE_MAX,
    CMD_VOICE_MIN,
    CMD_VOICE_MIDDLE,
    CMD_OPEN_CAMERA,
    CMD_CLOSE_CAMERA,
    CMD_SWITCH_MODE,
    CMD_NONE  // 无匹配指令
} CommandType;

// 回调函数指针类型定义
typedef void (*CommandHandler)(void);

// 指令结构体
typedef struct {
    const uint8_t *command;      // 指令字符串
    int length;               // 指令长度
    CommandType type;         // 指令类型
    CommandHandler handler;   // 指令处理函数
} CommandDefinition;

// 字符串匹配上下文结构
typedef struct {
    uint8_t buffer[BM_MATCHER_BUF_LEN];           // 数据缓冲区，增加大小以处理更多指令
    int buffer_len;            // 当前缓冲区长度
    const CommandDefinition *commands;  // 指令定义数组
    int command_count;         // 指令数量
} StringMatcher;

void bm_matcher_init(StringMatcher *matcher, CommandDefinition commands[], int command_count);
CommandType bm_process_data(StringMatcher *matcher, const uint8_t *data, uint16_t length);
void bm_matcher_reset(StringMatcher *matcher);
BOOL_T bm_is_matcher(const uint8_t *data, uint16_t length);

#ifdef __cplusplus
}
#endif

#endif /* __BM_VOICE_COMMAND_H__ */