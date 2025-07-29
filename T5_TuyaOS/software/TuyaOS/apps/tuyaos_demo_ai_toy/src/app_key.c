/**
 * @file app_key.c
 * @author www.tuya.com
 * @brief app_key module is used to 
 * @version 0.1
 * @date 2022-10-28
 *
 * @copyright Copyright (c) tuya.inc 2022
 *
 */

#include "tkl_gpio.h"
#include "tal_log.h"
#include "tal_system.h"
#include "app_key.h"
#include "tuya_device_cfg.h"

/**
 * @brief key gpio init, creat key thread
 *
 * @param[in] pin_id: key pin id
 * 
 * @return none
 */
VOID_T app_key_init(TUYA_GPIO_NUM_E pin_id)
{
    OPERATE_RET rt = OPRT_OK;

    /* init key gpio */
    TUYA_GPIO_BASE_CFG_T key_cfg = {
        .mode = TUYA_GPIO_PULLUP,
        .direct = TUYA_GPIO_INPUT,
        .level = TUYA_GPIO_LEVEL_HIGH
    };
    TUYA_CALL_ERR_LOG(tkl_gpio_init(pin_id, &key_cfg));

    TUYA_GPIO_LEVEL_E read_level = TUYA_GPIO_LEVEL_HIGH;
    UINT32_T time_start = 0, timer_end = 0;
    UINT32_T key_flag = 0;
    UINT32_T time_arr[3] = {0,};
    for (;;) {
        TUYA_CALL_ERR_LOG(tkl_gpio_read(pin_id, &read_level));

        if (TUYA_GPIO_LEVEL_LOW == read_level) {
            tal_system_sleep(5);
            TUYA_CALL_ERR_LOG(tkl_gpio_read(pin_id, &read_level));
            if (TUYA_GPIO_LEVEL_LOW != read_level) {
                key_flag = 1;
                tal_system_sleep(5);
                continue; // jitter
            }
            time_start = tal_system_get_millisecond();
            time_arr[2] = time_arr[1];
            time_arr[1] = time_arr[0];
            time_arr[0] = time_start;
            while (TUYA_GPIO_LEVEL_LOW == read_level) {
                tal_system_sleep(30);
                TUYA_CALL_ERR_LOG(tkl_gpio_read(pin_id, &read_level));
                timer_end = tal_system_get_millisecond();
            }
            if (timer_end - time_start < LONE_PRESS_TIME) {
                TUYA_CALL_ERR_LOG(tkl_gpio_write(BM_T5_POWER_PIN, TUYA_GPIO_LEVEL_LOW));
                bk_printf("[%s %d]---------------不足3s关机\r\n",__func__, __LINE__);
                return;
            } else {
                bk_printf("[%s %d]---------------开机成功\r\n",__func__, __LINE__);
                return;
            }
        } else if (key_flag == 0) {
            bk_printf("[%s %d]---------------(%d)重启成功\r\n",__func__, __LINE__, read_level);
            return;
        } else {
            bk_printf("[%s %d]---------------不足3s关机\r\n",__func__, __LINE__);
            return;
        }
    }
    return;
}
