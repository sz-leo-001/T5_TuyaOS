/**
 * @file bm_app_voice.c
 * @author leo brain mind (优化: Doubao)
 * @brief app voice module is used to 
 * @version 0.2
 * @date 2025-07-07
 *
 * @copyright Copyright (c) tuya.inc 2025
 *
 */

#include "tkl_gpio.h"
#include "tal_log.h"
#include "tal_uart.h"
#include "tkl_semaphore.h"
#include "tal_thread.h"
#include "tuya_device_cfg.h"
#include "bm_app_voice.h"

#define UART_BAUDRATE_115200                            115200
#define APP_VOICE_DATA_LEN                              8
#define APP_VOICE_DATA_HEAD                             0xA5
#define APP_VOICE_DATA_HEAD1                            0xFA
#define APP_VOICE_DATA_TAIL                             0xFB
#define APP_VOICE_DATA_ID                               0x00

#define APP_VOICE_WAKEUP_CMD                            0x81
#define APP_VOICE_UNWAKEUP_CMD                          0x82

#define APP_VOICE_WAKE_UP                               0x01
#define APP_VOICE_WANT_DEL                              0xCC
#define APP_VOICE_EXIT_DEL                              0xCF
#define APP_VOICE_DEL_WORD                              0xCD
#define APP_VOICE_NAME_LIMIT                            0xC8
#define APP_VOICE_LEARN_WORD                            0xF0
#define APP_VOICE_LEARN_SUCC                            0xF1
#define APP_VOICE_EXIT_LEARN                            0xF2

// 声明命令处理函数
STATIC void handle_voice_wake_up(void);
STATIC void handle_voice_want_del(void);
STATIC void handle_voice_exit_del(void);
STATIC void handle_voice_exit_learn(void);
STATIC void handle_voice_del_word(void);
STATIC void handle_voice_name_limit(void);
STATIC void handle_voice_learn_word(void);
STATIC void handle_voice_learn_succ(void);

// 命令处理函数指针类型定义
typedef void (*VoiceCmdHandler)(void);
// 命令与处理函数的映射结构
typedef struct {
    UINT8_T cmd;
    VoiceCmdHandler handler;
} VoiceCmdMap;

// 命令映射表
STATIC const VoiceCmdMap cmd_map[] = {
    {APP_VOICE_WAKE_UP,      handle_voice_wake_up},
    {APP_VOICE_WANT_DEL,     handle_voice_want_del},
    {APP_VOICE_EXIT_DEL,     handle_voice_exit_del},
    {APP_VOICE_DEL_WORD,     handle_voice_del_word},
    {APP_VOICE_NAME_LIMIT,   handle_voice_name_limit},
    {APP_VOICE_LEARN_WORD,   handle_voice_learn_word},
    {APP_VOICE_LEARN_SUCC,   handle_voice_learn_succ},
    {APP_VOICE_EXIT_LEARN,   handle_voice_exit_learn}
};
    // 命令映射表长度
#define CMD_MAP_LEN (sizeof(cmd_map) / sizeof(cmd_map[0]))

STATIC UINT8_T rx_buf[APP_VOICE_DATA_LEN] = {0};
STATIC BOOL_T is_initialized = FALSE;
STATIC UINT8_T s_bm_unwakeup_flag = 0;
TKL_SEM_HANDLE app_voice_sem;
STATIC UINT8_T s_bm_voice_state = 1;

// 命令处理函数实现
STATIC void handle_voice_wake_up(void)
{
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
}

STATIC void handle_voice_want_del(void)
{
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    ty_ai_toy_alert(TOY_ALART_TYPE_BM_WANT_DEL, TRUE);
    s_bm_unwakeup_flag = 1;
}

STATIC void handle_voice_exit_del(void)
{
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    ty_ai_toy_alert(TOY_ALART_TYPE_BM_EXIT_DEL, TRUE);
}

STATIC void handle_voice_exit_learn(void)
{
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    ty_ai_toy_alert(TOY_ALART_TYPE_BM_EXIT_LEARN, TRUE);
}

STATIC void handle_voice_del_word(void)
{
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    ty_ai_toy_alert(TOY_ALART_TYPE_BM_DEL_NAME, TRUE);
}

STATIC void handle_voice_name_limit(void)
{
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    ty_ai_toy_alert(TOY_ALART_TYPE_BM_LEARN_LIMIT, TRUE);
}

STATIC void handle_voice_learn_word(void)
{
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    ty_ai_toy_alert(TOY_ALART_TYPE_BM_LEARN_NAME, TRUE);
    s_bm_unwakeup_flag = 1;
}

STATIC void handle_voice_learn_succ(void)
{
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    ty_ai_toy_alert(TOY_ALART_TYPE_BM_LEARN_SUCC, TRUE);
}

STATIC void handle_voice_unwake_up(void)
{
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    // 实现学习成功的处理逻辑
    if (s_bm_unwakeup_flag) {
        s_bm_unwakeup_flag = 0;
        ty_ai_toy_alert(TOY_ALART_TYPE_BM_UNWAKEUP, TRUE);
    }
}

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
        //bk_printf("-------[%s %d]0x%x \n",__func__, __LINE__,rx_char);
    }
    if (rx_bytes != APP_VOICE_DATA_LEN) {
        bk_printf("-------[%s %d] failed rx_char=0x%x \n",__func__, __LINE__,rx_char);
    } else {
        memcpy(rx_buf, tmp_buf, APP_VOICE_DATA_LEN);
        tkl_semaphore_post(app_voice_sem);
    }
    return;
}

// 计算校验和 (从第0字节到第5字节)
STATIC UINT8_T app_voice_calc_checksum(UINT8_T *data)
{
    UINT8_T sum = 0;
    for (int i = 0; i < APP_VOICE_DATA_LEN - 2; i++) {
        sum += data[i];
    }
    return sum;
}

STATIC VOID_T app_voice_task(VOID_T *arg)
{
    int cnt = 0;
    uint8_t uart_sum = 0;
    UINT8_T local_buf[APP_VOICE_DATA_LEN] = {0};
    UINT8_T cmd = 0;
    int i = 0;

    while (1) {
        if (tkl_semaphore_wait(app_voice_sem, 0xffffffff) != OPRT_OK) {
            continue;
        }
        memcpy(local_buf, rx_buf, APP_VOICE_DATA_LEN);

        // 验证帧头和帧尾
        if (local_buf[0] != APP_VOICE_DATA_HEAD || local_buf[1] != APP_VOICE_DATA_HEAD1 || local_buf[APP_VOICE_DATA_LEN - 1] != APP_VOICE_DATA_TAIL) {
            TAL_PR_ERR("Protocol validation failed: 0x%02X, 0x%02X, 0x%02X", local_buf[0], local_buf[1], local_buf[APP_VOICE_DATA_LEN - 1]);
            continue;
        }
        if (local_buf[2] != APP_VOICE_DATA_ID) {
            TAL_PR_ERR("Protocol ID failed: 0x%02X", local_buf[2]);
            continue;
        }
        uart_sum = app_voice_calc_checksum(local_buf);
        if (local_buf[APP_VOICE_DATA_LEN - 2] != uart_sum) {
            TAL_PR_ERR("Protocol checksum failed: 0x%02X,0x%02x", local_buf[APP_VOICE_DATA_LEN - 2], uart_sum);
            continue;
        } else {
            // 检查命令是否在有效范围内
            if (local_buf[3] == APP_VOICE_WAKEUP_CMD) {
                TAL_PR_DEBUG("Received wakeup command");
                cmd = local_buf[4];
                
                // 查找并执行对应的处理函数
                for (i = 0; i < CMD_MAP_LEN; i++) {
                    if (cmd_map[i].cmd == cmd) {
                        if (cmd_map[i].handler) {
                            cmd_map[i].handler();
                        } else {
                            TAL_PR_WARN("No handler for cmd: 0x%02X", cmd);
                        }
                        break;
                    }
                }
                // 未找到匹配的命令
                if (i == CMD_MAP_LEN) {
                    TAL_PR_ERR("Unknown wakeup subcommand: 0x%02X", cmd);
                }
            } else if (local_buf[3] == APP_VOICE_UNWAKEUP_CMD) {
                handle_voice_unwake_up();
            } else {
                TAL_PR_ERR("Protocol CMD failed: 0x%02X", local_buf[3]);
            }
        }
        tkl_system_sleep(10);
    }
}

STATIC VOID bm_open_uart0()
{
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
    TUYA_CALL_ERR_LOG(tkl_uart_deinit(APP_VOICE_UART));
    rt = tkl_uart_init(APP_VOICE_UART, &cfg);
    if (rt != OPRT_OK) {
        TAL_PR_ERR("UART initialization failed: %d", rt);
        return;
    }
}

VOID bm_close_voice()
{
    TAL_PR_DEBUG("[%s %d]--------------------------(%d)", __func__, __LINE__,s_bm_voice_state);
    if (s_bm_voice_state == 1) {
        s_bm_voice_state = 0;
        OPERATE_RET rt = OPRT_OK;

        TUYA_GPIO_BASE_CFG_T voice_touch_cfg = {
            .mode = TUYA_GPIO_FLOATING,
            .direct = TUYA_GPIO_OUTPUT,
            .level = TUYA_GPIO_LEVEL_LOW
        };
        TUYA_CALL_ERR_LOG(tkl_gpio_irq_disable(BM_VOICE_TOUCH_CFG_PIN));
        TUYA_CALL_ERR_LOG(tkl_gpio_init(BM_VOICE_TOUCH_CFG_PIN, &voice_touch_cfg));
        TUYA_CALL_ERR_LOG(tkl_uart_deinit(APP_VOICE_UART));

        //TAL_PR_DEBUG("[%s %d]--------------------------close", __func__, __LINE__);
        TUYA_CALL_ERR_LOG(tkl_gpio_write(BM_VOICE_POWER_EN, TUYA_GPIO_LEVEL_LOW));
    }
}

VOID bm_open_voice()
{
    TAL_PR_DEBUG("[%s %d]--------------------------(%d)", __func__, __LINE__,s_bm_voice_state);
    if (s_bm_voice_state == 0) {
        s_bm_voice_state = 1;
        OPERATE_RET rt = OPRT_OK;
        TUYA_CALL_ERR_LOG(tkl_gpio_write(BM_VOICE_POWER_EN, TUYA_GPIO_LEVEL_HIGH));
        bm_open_uart0();
        //TAL_PR_DEBUG("[%s %d]--------------------------open", __func__, __LINE__);
        tkl_system_sleep(800);
        //TAL_PR_DEBUG("[%s %d]--------------------------tkl_gpio_irq_enable", __func__, __LINE__);

        TUYA_GPIO_BASE_CFG_T voice_touch_cfg = {
        .mode = TUYA_GPIO_PULLUP,
        .direct = TUYA_GPIO_INPUT,
        .level = TUYA_GPIO_LEVEL_HIGH
        };
        TUYA_CALL_ERR_LOG(tkl_gpio_init(BM_VOICE_TOUCH_CFG_PIN, &voice_touch_cfg));
        TUYA_CALL_ERR_LOG(tkl_gpio_irq_enable(BM_VOICE_TOUCH_CFG_PIN));
    }
}

VOID_T app_voice_init()
{
    if (is_initialized) {
        TAL_PR_WARN("Voice module already initialized");
        return;
    }

    OPERATE_RET rt = OPRT_OK;
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
    bm_open_uart0();

    // 初始化信号量
    rt = tkl_semaphore_create_init(&app_voice_sem, 0, 1);
    if (rt != OPRT_OK) {
        TAL_PR_ERR("Failed to create semaphore: %d", rt);
        return;
    }

    // 注册UART接收中断回调
    tkl_uart_rx_irq_cb_reg(APP_VOICE_UART, app_voice_isr);

    /* start key thread */
    THREAD_HANDLE app_voice_task_handle;
    THREAD_CFG_T thread_cfg = {
        .thrdname = "app_voice_task",
        .priority = THREAD_PRIO_6,
        .stackDepth = 1024 * 4
    };
    TUYA_CALL_ERR_LOG(tal_thread_create_and_start(&app_voice_task_handle, NULL, NULL, app_voice_task, NULL, &thread_cfg));
    TAL_PR_DEBUG("[%s %d]+++++++++++++",__func__, __LINE__);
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

