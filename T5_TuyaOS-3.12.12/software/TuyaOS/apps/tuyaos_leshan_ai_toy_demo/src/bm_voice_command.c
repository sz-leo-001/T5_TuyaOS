/**
* @file bm_voice_command.c
* @author leo brain mind
* @brief voice command module is used to 
* @version 0.1
* @date 2025-07-10
*
* @copyright Copyright (c) bm 2025
*
*/

#include "tuya_cloud_types.h"
#include "tuya_iot_com_api.h"
#include "tal_log.h"
#include "string.h"
#include "bm_voice_command.h"

static const uint8_t *bm_cmd_key[] = {"音量","声","摄像头","模式"};
static const size_t bm_cmd_key_count = sizeof(bm_cmd_key) / sizeof(bm_cmd_key[0]);

// 初始化字符串匹配器
void bm_matcher_init(StringMatcher *matcher, CommandDefinition commands[], int command_count)

{
    memset(matcher->buffer, 0, sizeof(matcher->buffer));
    matcher->buffer_len = 0;
    matcher->commands = commands;
    matcher->command_count = command_count;
}

BOOL_T bm_is_matcher(const uint8_t *data, uint16_t length)
{
    if (!data || length <= 0) return FALSE;

    for (size_t i = 0; i < bm_cmd_key_count; i++) {
        const uint8_t *keyword = bm_cmd_key[i];
        size_t keyword_len = strlen((const char *)keyword);
        
        if (length >= keyword_len) {
            const uint8_t *pos = memmem(data, length, keyword, keyword_len);
            if (pos) {
                return TRUE; // 找到匹配的关键字
            }
        }
    }
    return FALSE; // 未找到任何匹配
}

// 辅助函数：检查缓冲区中是否存在匹配的指令
static CommandType check_commands_in_buffer(StringMatcher *matcher)
{
    CommandDefinition *cmd = NULL;
    uint8_t *pos = NULL;
    //TAL_PR_DEBUG("[%s %d]+++++++++++++(%s,%d)",__func__, __LINE__, matcher->buffer,matcher->buffer_len);
    for (int i = 0; i < matcher->command_count; i++) {
        cmd = &matcher->commands[i];
        if (cmd->command == NULL) {
            TAL_PR_ERR("[%s %d] Command %d has NULL command string(%s)", __func__, __LINE__, i,matcher->commands[i].command);
            continue;
        }
        //TAL_PR_DEBUG("[%s %d]+++++++++++++(%s,%d)(%s)",__func__, __LINE__, matcher->buffer,matcher->buffer_len, cmd->command);
        if (matcher->buffer_len >= cmd->length) {
            //pos = strstr(matcher->buffer, cmd->command);
            pos = memmem(matcher->buffer, matcher->buffer_len, cmd->command, cmd->length);
            if (pos) {
                // 执行处理函数
                if (cmd->handler) {
                    cmd->handler();
                }
                return cmd->type;
            }
        }
    }
    
    return CMD_NONE;
}

CommandType bm_process_data(StringMatcher *matcher, const uint8_t *data, uint16_t length)
{
    if (!matcher || !data || length <= 0) return CMD_NONE;

    uint16_t available_space = BM_MATCHER_BUF_LEN - matcher->buffer_len;
    uint16_t bytes_to_copy;
    uint16_t processed = 0;
    //TAL_PR_DEBUG("[%s %d]+++++++++++++(%s,%d)",__func__, __LINE__, data, length);

    // 处理所有输入数据
    while (processed < length) {
        // 计算本次可复制的最大字节数（避免溢出缓冲区）
        bytes_to_copy = MIN(length - processed, available_space);
        
        // 复制数据到缓冲区
        memcpy(matcher->buffer + matcher->buffer_len, data + processed, bytes_to_copy);
        matcher->buffer_len += bytes_to_copy;
        processed += bytes_to_copy;
        available_space -= bytes_to_copy;

        // 检查缓冲区中是否有匹配的指令
        CommandType result = check_commands_in_buffer(matcher);
        if (result != CMD_NONE) {
            //TAL_PR_DEBUG("[%s %d]+++++++++++++++++(%s,%d)",__func__, __LINE__, data, length);
            return result;
        }

        // 如果缓冲区已满或剩余数据不足，需要滑动窗口
        if (available_space == 0) {
            // 滑动窗口：保留最近的数据，腾出空间
            memmove(matcher->buffer, matcher->buffer + (matcher->buffer_len - BM_MAX_COMMAND_LEN), BM_MAX_COMMAND_LEN);
            matcher->buffer_len = BM_MAX_COMMAND_LEN;
            available_space = BM_MATCHER_BUF_LEN - BM_MAX_COMMAND_LEN;
        }
    }

    return CMD_NONE;
}

// 重置匹配器状态
void bm_matcher_reset(StringMatcher *matcher)
{
    memset(matcher->buffer, 0, sizeof(matcher->buffer));
    matcher->buffer_len = 0;
}
