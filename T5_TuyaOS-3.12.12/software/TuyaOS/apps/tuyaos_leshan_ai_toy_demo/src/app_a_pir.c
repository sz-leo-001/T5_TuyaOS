/**
* @file app_a_voice.c
* @author leo brain mind
* @brief app voice module is used to 
* @version 0.1
* @date 2025-06-05
*
* @copyright Copyright (c) tuya.inc 2025
*
*/

#include "tkl_gpio.h"
#include "tal_log.h"
#include "audio_recorder.h"

#include "app_a_pir.h"

#define APP_PIR_GPIO                        TUYA_GPIO_NUM_18

STATIC VOID app_pri_irq(VOID *args) 
{
    //audio_recorder_start();
    bk_printf("-------------------------------------------------------[%s %d]\r\n", __func__, __LINE__);
}


VOID_T app_pir_init()
{
    OPERATE_RET rt = OPRT_OK;

    TUYA_GPIO_BASE_CFG_T pir_cfg = {
        .mode = TUYA_GPIO_PULLUP,
        .direct = TUYA_GPIO_INPUT,
        .level = TUYA_GPIO_LEVEL_LOW
    };
    TUYA_CALL_ERR_LOG(tkl_gpio_init(APP_PIR_GPIO, &pir_cfg));
    TAL_PR_DEBUG("+++++++++++++[%s %d]",__func__, __LINE__);

    TUYA_GPIO_IRQ_T irq_cfg;
    irq_cfg.mode = TUYA_GPIO_IRQ_RISE;
    irq_cfg.cb = app_pri_irq;
    irq_cfg.arg = (void *)(intptr_t)APP_PIR_GPIO;
    TUYA_CALL_ERR_LOG(tkl_gpio_irq_init(APP_PIR_GPIO, &irq_cfg));
    TUYA_CALL_ERR_LOG(tkl_gpio_irq_enable(APP_PIR_GPIO));

    return;
}
