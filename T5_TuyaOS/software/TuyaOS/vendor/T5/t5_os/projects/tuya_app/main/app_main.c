#include "bk_private/bk_init.h"
#include <components/system.h>
#include <components/ate.h>
#include <os/os.h>
#include <components/shell_task.h>
#include "tuya_cloud_types.h"
#include "FreeRTOS.h"
#include "modules/pm.h"
#include "media_service.h"
#include "modules/pm.h"
#include "tkl_audio_enc.h"

extern void tuya_app_main(void);
extern void user_reg_usbenum_cb(void);
extern void rtos_set_user_app_entry(beken_thread_function_t entry);
extern VOID_T tkl_system_sleep(CONST UINT_T num_ms);

#include "FreeRTOS.h"
#include "task.h"
#include "tkl_system.h"
#include "tkl_watchdog.h"
#include "driver/wdt.h"
#include "tkl_gpio.h"

TaskHandle_t __wdg_handle;
static void __feed_wdg(void *arg)
{
#define WDT_TIME    30000
    TUYA_WDOG_BASE_CFG_T cfg = {.interval_ms = WDT_TIME};
    tkl_watchdog_init(&cfg);

    while (1) {
        tkl_watchdog_refresh();
        tkl_system_sleep(WDT_TIME / 2);
    }
}

static void bm_power_detection_key()
{
    OPERATE_RET rt = OPRT_OK;
    TUYA_GPIO_BASE_CFG_T bm_t5_power_cfg = {
        .mode = TUYA_GPIO_PUSH_PULL,  // 修改为推挽输出
        .direct = TUYA_GPIO_OUTPUT,
        .level = TUYA_GPIO_LEVEL_NONE
    };
    tkl_gpio_init(TUYA_GPIO_NUM_18, &bm_t5_power_cfg);
    tkl_gpio_write(TUYA_GPIO_NUM_18, TUYA_GPIO_LEVEL_HIGH);

    /* init key gpio */
    TUYA_GPIO_BASE_CFG_T key_cfg = {
        .mode = TUYA_GPIO_PULLUP,
        .direct = TUYA_GPIO_INPUT,
        .level = TUYA_GPIO_LEVEL_HIGH
    };
    tkl_gpio_init(TUYA_GPIO_NUM_23, &key_cfg);

    TUYA_GPIO_LEVEL_E read_level = TUYA_GPIO_LEVEL_HIGH;
    UINT32_T time_start = 0, timer_end = 0;
    UINT32_T key_flag = 0;

    for (;;) {
        tkl_gpio_read(TUYA_GPIO_NUM_23, &read_level);

        if (TUYA_GPIO_LEVEL_LOW == read_level) {
            tal_system_sleep(5);
            tkl_gpio_read(TUYA_GPIO_NUM_23, &read_level);
            if (TUYA_GPIO_LEVEL_LOW != read_level) {
                key_flag = 1;
                tal_system_sleep(5);
                continue; // jitter
            }
            
            time_start = tal_system_get_millisecond();
            bk_printf("[%s %d]---------------检测到按键按下\r\n", __func__, __LINE__);
            
            while (TUYA_GPIO_LEVEL_LOW == read_level) {
                tal_system_sleep(30);
                tkl_gpio_read(TUYA_GPIO_NUM_23, &read_level);
                timer_end = tal_system_get_millisecond();
                
                if (timer_end - time_start >= 5000) {
                    bk_printf("[%s %d]---------------长按超时，退出检测\r\n", __func__, __LINE__);
                    goto EXIT_DETECTION;
                }
            }
            
            if (timer_end - time_start < 3000) {
                bk_printf("[%s %d]---------------短按（<3s），执行关机逻辑\r\n", __func__, __LINE__);
                tkl_gpio_write(TUYA_GPIO_NUM_18, TUYA_GPIO_LEVEL_LOW);
                goto EXIT_DETECTION;
            } else {
                bk_printf("[%s %d]---------------长按（>=3s），开机成功\r\n", __func__, __LINE__);
                goto EXIT_DETECTION;
            }
        } else if (key_flag == 0) {
            bk_printf("[%s %d]---------------引脚为高电平，重启成功\r\n", __func__, __LINE__);
            goto EXIT_DETECTION;
        } else {
            bk_printf("[%s %d]---------------检测到短按，执行关机逻辑\r\n", __func__, __LINE__);
            tkl_gpio_write(TUYA_GPIO_NUM_18, TUYA_GPIO_LEVEL_LOW);
            goto EXIT_DETECTION;
        }
    }

EXIT_DETECTION:
    /* 关键步骤：彻底释放GPIO资源 */
    tkl_gpio_irq_disable(TUYA_GPIO_NUM_23);
    // 2. 重置GPIO配置为默认状态
    key_cfg.mode = TUYA_GPIO_FLOATING;     // 浮空模式
    key_cfg.direct = TUYA_GPIO_INPUT;      // 输入方向
    key_cfg.level = TUYA_GPIO_LEVEL_HIGH;  // 默认高电平
    tkl_gpio_init(TUYA_GPIO_NUM_23, &key_cfg);
    
    // 3. 最后释放GPIO
    tkl_gpio_deinit(TUYA_GPIO_NUM_23);
    
    bk_printf("[%s %d]---------------开机检测完成，GPIO资源已释放\r\n", __func__, __LINE__);
    return;
}

#if (CONFIG_SYS_CPU0)
static beken_semaphore_t g_wait_cpu0_media_init_done_sem;
void user_app_main(void)
{
    rtos_get_semaphore(&g_wait_cpu0_media_init_done_sem, BEKEN_NEVER_TIMEOUT);
    rtos_deinit_semaphore(&g_wait_cpu0_media_init_done_sem);

    // disable shell echo for gpio test
    shell_echo_set(0);

    extern int tkl_sleep_param_check_and_set(void);
    tkl_sleep_param_check_and_set();

    extern void tuya_app_main(void);
    tuya_app_main();

#if (CONFIG_TUYA_TEST_CLI)
    extern int cli_tuya_test_init(void);
    cli_tuya_test_init();
#endif

}
#endif

int main(void)
{
#if (CONFIG_SYS_CPU0)
    bm_power_detection_key();
    bk_printf("-------- left heap: %d, reset reason: %x\r\n",
            xPortGetFreeHeapSize(), bk_misc_get_reset_reason() & 0xFF);
    extern int tuya_upgrade_main(void);
    extern TUYA_OTA_PATH_E tkl_ota_is_under_seg_upgrade(void);
    bk_err_t ret = BK_FAIL;
    ret = rtos_init_semaphore_ex(&g_wait_cpu0_media_init_done_sem, 1, 0);
    if (BK_OK != ret) {
        bk_printf("%s semaphore init failed\n", __func__);
        return ret;
    }

    if(TUYA_OTA_PATH_INVALID != tkl_ota_is_under_seg_upgrade()) {
        extern VOID_T tkl_system_psram_malloc_force_set(BOOL_T enable);
        tkl_system_psram_malloc_force_set(TRUE);
        bk_printf("goto tuya_upgrade_main\r\n");
        rtos_set_user_app_entry((beken_thread_function_t)tuya_upgrade_main);
    } else {
        if (!ate_is_enabled()) {
            bk_printf("go to tuya\r\n");
            rtos_set_user_app_entry((beken_thread_function_t)user_app_main);
        } else {
            // in ate mode, feed dog
            xTaskCreate(__feed_wdg, "feed_wdg", 1024, NULL, 6, (TaskHandle_t * const )&__wdg_handle);
        }
    }
    // bk_set_printf_sync(true);
    // shell_set_log_level(BK_LOG_WARN);
#endif // CONFIG_SYS_CPUx
	bk_init();
    media_service_init();

#if (CONFIG_SYS_CPU1 && CONFIG_TUYA_LOG_OPTIMIZATION)
    bk_set_printf_enable(1);
#endif

extern OPERATE_RET tuya_ipc_init(void);
    tuya_ipc_init();
#if (CONFIG_SYS_CPU1)
    if (tuya_asr_enable()) {
        bk_printf("tuya_asr_init\r\n");
        extern VOID_T tkl_system_psram_malloc_force_set(BOOL_T enable);
        extern BOOL_T tuya_asr_enable(VOID_T);
        extern VOID _tuya_asr_int(VOID_T);
        tkl_system_psram_malloc_force_set(TRUE);
        // FIXME: set cpu freq to 480M only for asr
        bk_pm_module_vote_cpu_freq(PM_DEV_ID_DECODER, PM_CPU_FRQ_480M);
        _tuya_asr_init();

    } else {
        bk_printf("user_asr_init\r\n");
        extern VOID_T tkl_system_psram_malloc_force_set(BOOL_T enable);
        extern VOID user_asr_int(VOID_T);
        tkl_system_psram_malloc_force_set(TRUE);
        // FIXME: set cpu freq to 480M only for asr
        bk_pm_module_vote_cpu_freq(PM_DEV_ID_DECODER, PM_CPU_FRQ_480M);
        user_asr_init();
    }

    // init opus encoder server in cpu1
    extern OPERATE_RET tuya_ai_encoder_opus_server_handle(VOID *para);
    tkl_audio_enc_server_init(tuya_ai_encoder_opus_server_handle);

extern void tkl_fs_init(void);
    tkl_fs_init();
    // xTaskCreate(__fs_test, "fs_test", 4096, NULL, 6, (TaskHandle_t * const )&__fs_test_handle);
#endif


#if (CONFIG_SYS_CPU0)
    // init opus client in cpu0
    tkl_audio_enc_client_init();

    if(g_wait_cpu0_media_init_done_sem) {
        rtos_set_semaphore(&g_wait_cpu0_media_init_done_sem);
    }
#endif

    return 0;
}

/*
    * @brief  tuya_asr_enable
    * @param  none
    *
    * @return BOOL_T return TRUE if enable asr, FALSE if disable asr
    * @note   this function is weak, user can override it
    *         if user want to disable asr, just return FALSE
 */
__attribute__((weak)) VOID _tuya_asr_init(VOID_T)
{
    extern VOID_T tuya_asr_init(VOID_T);
    tuya_asr_init();
}

__attribute__((weak)) VOID user_asr_init(VOID_T)
{
    return;
}

__attribute__((weak)) BOOL_T tuya_asr_enable(VOID_T)
{
    return TRUE;
}
__attribute__((weak)) uint8_t tuya_vad_enable(void)
{
    return 0;
}


