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
#include "tal_thread.h"
#include "tal_sw_timer.h"
#include "tuya_ai_display.h"
#include "uni_log.h"
#include "base_event.h"
#include "smart_frame.h"
#ifdef ENABLE_WIFI_SERVICE
#include "tuya_iot_wifi_api.h"
#else
#include "tuya_iot_base_api.h"
#endif
#include "app_touch.h"
//#include "app_led.h"
//#include "dp_process.h"

/***********************************************************
************************macro define************************
***********************************************************/

/***********************************************************
***********************typedef define***********************
***********************************************************/


/***********************************************************
********************function declaration********************
***********************************************************/


/***********************************************************
***********************variable define**********************
***********************************************************/
STATIC TUYA_GPIO_NUM_E sg_touch_pin_id=0;
STATIC TIMER_ID sw_timer_id = NULL;
STATIC BOOL_T is_running = FALSE;
STATIC BOOL_T is_stop = TRUE;
STATIC UINT32_T touch_show_hold = 0;
THREAD_HANDLE touch_task_handle=NULL;
/***********************************************************
***********************function define**********************
***********************************************************/

/**
 * @brief touch thread task, judge whether the touch panel is pressed, long or short press
 *
 * @param[in] args: Parameters when the task is created
 * 
 * @return none
 */
STATIC VOID_T app_touch_task(VOID_T *args)
{
    OPERATE_RET op_ret = OPRT_OK;
    TUYA_GPIO_LEVEL_E read_level = TUYA_GPIO_LEVEL_HIGH;
    UINT32_T time_start = 0, timer_end = 0;
    is_running = TRUE;
    is_stop = FALSE;

    PR_NOTICE("%s, app touch task thread enter", __func__);

    while (is_running) {
        tkl_gpio_read(sg_touch_pin_id, &read_level);
        if (TUYA_GPIO_LEVEL_LOW == read_level) {
            tal_system_sleep(3);
            tkl_gpio_read(sg_touch_pin_id, &read_level);
            if (TUYA_GPIO_LEVEL_LOW != read_level) {
                continue; // jitter
            }

            time_start = tal_system_get_millisecond();
            while (TUYA_GPIO_LEVEL_LOW == read_level) {
                tal_system_sleep(30);
                tkl_gpio_read(sg_touch_pin_id, &read_level);
                timer_end = tal_system_get_millisecond();
#if 1
                if (timer_end - time_start >= 100) {
                    TAL_PR_DEBUG("touch press, start sw timer\n");
                    //---add functions
                    if (touch_show_hold==0)
                    {
                        touch_show_hold = 1;
                        //tal_sw_timer_stop(sw_timer_id);
                        PR_NOTICE("%s, app touch task thread: Touched", __func__);
                        tal_sw_timer_start(sw_timer_id, 5 * 1000, TAL_TIMER_ONCE);
                        tuya_ai_display_msg("TOUCH", strlen("TOUCH"), TY_DISPLAY_TP_EMOJI);
                    }
                    else{
                        tal_sw_timer_stop(sw_timer_id);
                        tal_sw_timer_start(sw_timer_id, 5 * 1000, TAL_TIMER_ONCE);
                    }
                    break;
                }
                
#endif 
            }
        }
        tal_system_sleep(100);
    }
    is_stop = TRUE;
    tkl_thread_release(touch_task_handle);
    return;
}

/**
 * @brief software timer callback
 *
 * @param[in] :
 *
 * @return none
 */
STATIC VOID_T __touch_timer_cb(TIMER_ID timer_id, VOID_T *arg)
{
    PR_NOTICE("%s, app touch task thread: sw timer is up", __func__);
    //---stop touch eye show, switch back to "neutral" eye show
    touch_show_hold = 0;
    tuya_ai_display_msg("NEUTRAL", strlen("NEUTRAL"), TY_DISPLAY_TP_EMOJI);

}

/**
 * @brief touch gpio init, creat touch thread
 *
 * @param[in] pin_id: touch pin id
 * 
 * @return none
 */
VOID_T app_touch_init(void)
{
    OPERATE_RET rt = OPRT_OK;

    /* init touch gpio */
    TUYA_GPIO_BASE_CFG_T touch_cfg = {
        .mode = TUYA_GPIO_PULLUP,
        .direct = TUYA_GPIO_INPUT,
        .level = TUYA_GPIO_LEVEL_HIGH
    };
    TUYA_CALL_ERR_LOG(tkl_gpio_init(TOUCH_CFG_PIN, &touch_cfg));
    sg_touch_pin_id = TOUCH_CFG_PIN;

    // create monitor timer
    TUYA_CALL_ERR_GOTO(tal_sw_timer_create(__touch_timer_cb, NULL, &sw_timer_id), __EXIT);    

    /* start touch thread */
    THREAD_CFG_T thread_cfg = {
        .thrdname = "touch_task",
        .priority = THREAD_PRIO_6,
        .stackDepth = 4096
    };
    TUYA_CALL_ERR_LOG(tkl_thread_create_in_psram(&touch_task_handle, thread_cfg.thrdname, thread_cfg.stackDepth, thread_cfg.priority, app_touch_task, NULL));
    __EXIT:
    return;
}

/**
 * @brief touch press deinit
 *
 * @return none
 */
void app_touch_deinit(void)
{
    // if not running, return
    if (!is_running)
        return;

    //ty_unsubscribe_event(EVENT_POST_ACTIVATE, "ai_toy", _event_active_cb);

    // stop thread
    is_running = FALSE;
    while (!is_stop) {
        tkl_system_sleep(10);
    }
    TAL_PR_DEBUG("touch thread exit");

    tal_sw_timer_stop(sw_timer_id);
    tal_sw_timer_delete(sw_timer_id);
    sw_timer_id = NULL;

    return;
}


