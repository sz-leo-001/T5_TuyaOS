/**
 * @file app_a_voice.c
 * @author leo brain mind (优化: Doubao)
 * @brief app voice module is used to 
 * @version 0.2
 * @date 2025-06-10
 *
 * @copyright Copyright (c) tuya.inc 2025
 *
 */

#include "tkl_gpio.h"
#include "tal_log.h"
#include "tal_uart.h"
#include "tkl_semaphore.h"
#include "tal_thread.h"

#include "app_a_voice.h"

#define APP_VOICE_UART                                  TUYA_UART_NUM_2
#define UART_BAUDRATE_115200                            115200
#define APP_VOICE_DATA_LEN                              5
#define APP_VOICE_DATA_HEAD                             0xAA
#define APP_VOICE_DATA_HEAD1                            0x55
#define APP_VOICE_DATA_TAIL                             0xFB

#define APP_VOICE_WAKEUP                                0x01
#define APP_VOICE_DOWN_VOLUME                           0x02
#define APP_VOICE_UP_VOLUME                             0x03
#define APP_VOICE_MIN_VOLUME                            0x04
#define APP_VOICE_MAX_VOLUME                            0x06
#define APP_VOICE_MED_VOLUME                            0x05
#define APP_VOICE_AI_GESTURE                            0x07
#define APP_VOICE_AI_FACE                               0x08
#define APP_VOICE_WELCOME                               0x09
#define APP_VOICE_SUSPEND                               0x0A

// 命令处理函数指针类型定义
typedef void (*VoiceCmdHandler)(void);

STATIC UINT8_T rx_buf[APP_VOICE_DATA_LEN] = {0};
STATIC BOOL_T is_initialized = FALSE;
STATIC TKL_SEM_HANDLE app_voice_sem;

// 命令处理函数声明
STATIC void handle_wakeup(void);
STATIC void handle_down_volume(void);
STATIC void handle_up_volume(void);
STATIC void handle_min_volume(void);
STATIC void handle_max_volume(void);
STATIC void handle_med_volume(void);
STATIC void handle_ai_gesture(void);
STATIC void handle_ai_face(void);
STATIC void handle_suspend(void);

// 命令处理函数表
STATIC const VoiceCmdHandler cmd_handlers[] = {
    [APP_VOICE_WAKEUP]     = handle_wakeup,
    [APP_VOICE_DOWN_VOLUME] = handle_down_volume,
    [APP_VOICE_UP_VOLUME]   = handle_up_volume,
    [APP_VOICE_MIN_VOLUME]  = handle_min_volume,
    [APP_VOICE_MAX_VOLUME]  = handle_max_volume,
    [APP_VOICE_MED_VOLUME]  = handle_med_volume,
    [APP_VOICE_AI_GESTURE]  = handle_ai_gesture,
    [APP_VOICE_AI_FACE]     = handle_ai_face,
    [APP_VOICE_SUSPEND]     = handle_suspend,
};

STATIC void app_voice_isr(TUYA_UART_NUM_E port_num)
{
    UINT8_T rx_char;
    INT_T ret = 0;
    UINT32_T rx_bytes = 0;
    UINT8_T tmp_buf[APP_VOICE_DATA_LEN];

    while(rx_bytes < APP_VOICE_DATA_LEN) {
        ret = tkl_uart_read(port_num, &rx_char, 1);
        if (ret != 1) {
            break;
        }
        tmp_buf[rx_bytes] = rx_char;
        rx_bytes++;
        bk_printf("-------[%s %d]0x%x \n",__func__, __LINE__,rx_char);
    }
    if (rx_bytes != APP_VOICE_DATA_LEN) {
        bk_printf("-------[%s %d] failed rx_char=0x%x \n",__func__, __LINE__,rx_char);
    } else {
        memcpy(rx_buf, tmp_buf, APP_VOICE_DATA_LEN);
        tkl_semaphore_post(app_voice_sem);
    }
    return;
}

// 命令处理函数实现
STATIC void handle_wakeup(void) {
    TAL_PR_DEBUG("Voice command: Wakeup");
    // 这里可以添加唤醒相关的具体处理代码
}

STATIC void handle_down_volume(void) {
    TAL_PR_DEBUG("Voice command: Down Volume");
    // 这里可以添加降低音量的具体处理代码
}

STATIC void handle_up_volume(void) {
    TAL_PR_DEBUG("Voice command: Up Volume");
    // 这里可以添加提高音量的具体处理代码
}

STATIC void handle_min_volume(void) {
    TAL_PR_DEBUG("Voice command: Min Volume");
    // 这里可以添加最小音量的具体处理代码
}

STATIC void handle_max_volume(void) {
    TAL_PR_DEBUG("Voice command: Max Volume");
    // 这里可以添加最大音量的具体处理代码
}

STATIC void handle_med_volume(void) {
    TAL_PR_DEBUG("Voice command: Medium Volume");
    // 这里可以添加中等音量的具体处理代码
}

STATIC void handle_ai_gesture(void) {
    TAL_PR_DEBUG("Voice command: AI Gesture");
    // 这里可以添加AI手势识别的具体处理代码
}

STATIC void handle_ai_face(void) {
    TAL_PR_DEBUG("Voice command: AI Face");
    // 这里可以添加AI人脸识别的具体处理代码
}

STATIC void handle_suspend(void) {
    TAL_PR_DEBUG("Voice command: Suspend");
    // 这里可以添加休眠的具体处理代码
}

STATIC VOID_T app_voice_task(VOID_T *arg)
{
    int cnt = 0;
    tkl_semaphore_create_init(&app_voice_sem, 0, 1);
    UINT8_T local_buf[APP_VOICE_DATA_LEN] = {0};
    while (1) {
        tkl_semaphore_wait(app_voice_sem, 0xffffffff);
        memcpy(local_buf, rx_buf, APP_VOICE_DATA_LEN);

        // 验证帧头和帧尾
        if (local_buf[0] == APP_VOICE_DATA_HEAD && local_buf[1] == APP_VOICE_DATA_HEAD1 && local_buf[4] == APP_VOICE_DATA_TAIL) {
            UINT8_T cmd = local_buf[2];
            
            // 检查命令是否在有效范围内
            if (cmd < sizeof(cmd_handlers)/sizeof(cmd_handlers[0]) && cmd_handlers[cmd] != NULL) {
                cmd_handlers[cmd](); // 调用对应的命令处理函数
            } else {
                TAL_PR_ERR("Unknown voice command: 0x%02X", local_buf[2]);
            }
        } else {
            TAL_PR_ERR("Protocol validation failed: 0x%02X, 0x%02X, 0x%02X", local_buf[0], local_buf[1], local_buf[4]);
        }

        tkl_system_sleep(1000);
    }
}

// 发送欢迎消息
STATIC OPERATE_RET send_welcome_message(void) {
    UINT8_T tx_buf[APP_VOICE_DATA_LEN] = {
        APP_VOICE_DATA_HEAD, 
        APP_VOICE_DATA_HEAD1, 
        APP_VOICE_WELCOME, 
        0x00, 
        APP_VOICE_DATA_TAIL
    };
    return tkl_uart_write(APP_VOICE_UART, tx_buf, APP_VOICE_DATA_LEN);
}

VOID_T app_voice_init()
{
    if (is_initialized) {
        TAL_PR_WARN("Voice module already initialized");
        return;
    }
    
    TUYA_UART_BASE_CFG_T cfg;
    OPERATE_RET rt = OPRT_OK;

    // 初始化UART配置
    memset(&cfg, 0, sizeof(TUYA_UART_BASE_CFG_T));
    cfg.baudrate = UART_BAUDRATE_115200;
    cfg.databits = TUYA_UART_DATA_LEN_8BIT;
    cfg.parity = TUYA_UART_PARITY_TYPE_NONE;
    cfg.stopbits = TUYA_UART_STOP_LEN_1BIT;
    cfg.flowctrl = TUYA_UART_FLOWCTRL_NONE;
    
    // 初始化UART
    tkl_uart_deinit(APP_VOICE_UART);
    rt = tkl_uart_init(APP_VOICE_UART, &cfg);
    if (rt != OPRT_OK) {
        TAL_PR_ERR("UART initialization failed: %d", rt);
        return;
    }
    
    // 注册UART接收中断回调
    tkl_uart_rx_irq_cb_reg(APP_VOICE_UART, app_voice_isr);
    
    // 发送欢迎消息
    rt = send_welcome_message();
    if (rt != OPRT_OK) {
        TAL_PR_WARN("Failed to send welcome message: %d", rt);
    } else {
        TAL_PR_DEBUG("Voice module initialized successfully");
    }

    /* start key thread */
    THREAD_HANDLE app_voice_task_handle;
    THREAD_CFG_T thread_cfg = {
        .thrdname = "app_voice_task",
        .priority = THREAD_PRIO_6,
        .stackDepth = 1024
    };
    TUYA_CALL_ERR_LOG(tal_thread_create_and_start(&app_voice_task_handle, NULL, NULL, app_voice_task, NULL, &thread_cfg));
    
    // 标记为已初始化
    is_initialized = TRUE;
    return;
}

VOID_T app_voice_deinit()
{
    if (!is_initialized) {
        TAL_PR_WARN("Voice module not initialized");
        return;
    }
    // 释放UART资源
    tkl_uart_deinit(APP_VOICE_UART);
    tkl_semaphore_release(app_voice_sem);
    // 标记为未初始化
    is_initialized = FALSE;
    
    TAL_PR_DEBUG("Voice module deinitialized");
}    

