/**
 * @file ai_demo_input.c
 * @brief 
 * @version 0.1
 * @date 2025-03-21
 * 
 * @copyright Copyright (c) 2025 Tuya Inc. All Rights Reserved.
 * 
 * Permission is hereby granted, to any person obtaining a copy of this software and
 * associated documentation files (the "Software"), Under the premise of complying 
 * with the license of the third-party open source software contained in the software,
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software.
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 * 
 */

#include "tkl_gpio.h"
#include "tkl_audio.h"
#include "tkl_display.h"
#include "tkl_video_in.h"
#include "tkl_video_enc.h"
#include "tal_system.h"
#include "tal_time_service.h"
#include "uni_log.h"
#include "tuya_key.h"
#include "ai_demo_input.h"
#include "ai_demo_player.h"
#include "ai_demo_vad.h"
#include "ai_demo_asr.h"
#include "ai_demo_cfg.h"
#include "tuya_ai_output.h"
#include "tuya_ai_agent.h"
#include "tuya_ai_client.h"

#define LONG_KEY_TIME   400 // ms
#define AI_DEMO_INPUT_DELAY 300 // ms
#define MIN_VAD_ACTIVE_TIME 1000 // ms

typedef enum {
    RECORDER_STATUS_PROC,
    RECORDER_STATUS_STOPPING,
    RECORDER_STATUS_STOPPED,
} RECORDER_STATUS_E;

typedef struct {
    AI_DEMO_INPUT_CFG_T cfg;
    RECORDER_STATUS_E recorder_state;
    BOOL_T vad_upload_enable;
} AI_INPUT_CTX_T;

STATIC AI_INPUT_CTX_T ai_input_ctx;

STATIC VOID __ai_trigger_mode_hold(PUSH_KEY_TYPE_E type)
{
    if((type == LONG_KEY) || (type == NORMAL_KEY)) {
        if(ai_input_ctx.recorder_state != RECORDER_STATUS_STOPPED) {
            ai_input_ctx.recorder_state = RECORDER_STATUS_STOPPED;
            tuya_ai_input_stop();
            tuya_ai_output_stop(TRUE);
        }

        if(!tuya_ai_client_is_ready()) {
            ai_demo_player_alert(AT_NETWORK_DISCONNECT);
        } else {
            tuya_ai_input_start(TRUE);
            ai_input_ctx.recorder_state = RECORDER_STATUS_PROC;
        }
    } else if(type == RELEASE_KEY) {
        if(ai_input_ctx.recorder_state != RECORDER_STATUS_STOPPED) {
            // tal_system_sleep(AI_DEMO_INPUT_DELAY);
            ai_input_ctx.recorder_state = RECORDER_STATUS_STOPPED;
            tuya_ai_input_stop();
        }
    }
}

STATIC VOID __ai_trigger_mode_oneshot(PUSH_KEY_TYPE_E type)
{
    if(type == NORMAL_KEY) {
        if(!tuya_ai_client_is_ready()) {
            ai_demo_player_alert(AT_NETWORK_DISCONNECT);
            return ;
        }

        tuya_ai_input_stop();
        tuya_ai_output_stop(TRUE);
        tuya_ai_agent_event(AI_EVENT_CHAT_BREAK, 0);
        tal_system_sleep(AI_DEMO_INPUT_DELAY);

        ai_demo_player_alert(ALART_TYPE_WAKEUP);
        tal_system_sleep(AI_DEMO_INPUT_DELAY);

        ai_demo_vad_start();
        ai_input_ctx.vad_upload_enable = TRUE;
    }
}

STATIC VOID __ai_input_key(UINT_T port, PUSH_KEY_TYPE_E type, INT_T cnt)
{
    PR_DEBUG("------key evt: %d", type);

    if(SEQ_KEY == type) { // 切换AI交互模式
        ai_input_ctx.cfg.ai_trigger_mode++;
        if(ai_input_ctx.cfg.ai_trigger_mode > AI_TRIGGER_MODE_FREE) {
            ai_input_ctx.cfg.ai_trigger_mode = AI_TRIGGER_MODE_HOLD;
        }

        if(tuya_ai_output_is_playing()) {
            tuya_ai_agent_event(AI_EVENT_CHAT_BREAK, 0);
            tal_system_sleep(AI_DEMO_INPUT_DELAY);
            tuya_ai_output_stop(TRUE);
            tal_system_sleep(AI_DEMO_INPUT_DELAY);
        }

        switch(ai_input_ctx.cfg.ai_trigger_mode) {
            case AI_TRIGGER_MODE_HOLD:
                ai_demo_player_alert(ALART_TYPE_LONG_KEY_TALK);
                break;
            case AI_TRIGGER_MODE_ONE_SHOT:
                ai_demo_player_alert(ALART_TYPE_KEY_TALK);
                break;
            case AI_TRIGGER_MODE_WAKEUP:
                ai_demo_player_alert(ALART_TYPE_WAKEUP_TALK);
                break;
            case AI_TRIGGER_MODE_FREE:
                ai_demo_player_alert(ALART_TYPE_RANDOM_TALK);
                break;
            default:
                break;
        }

        ai_input_ctx.vad_upload_enable = FALSE; // VAD上传需要等ASR唤醒，或者按键唤醒

        if((ai_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_FREE) ||
            (ai_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_WAKEUP)) {
            tal_system_sleep(AI_DEMO_INPUT_DELAY);
            ai_demo_vad_start();
        } else {
            ai_demo_vad_stop();
        }
    } else { // 触发AI交互
        switch(ai_input_ctx.cfg.ai_trigger_mode) {
            case AI_TRIGGER_MODE_HOLD:
                __ai_trigger_mode_hold(type);
                break;
            case AI_TRIGGER_MODE_ONE_SHOT:
                __ai_trigger_mode_oneshot(type);
                break;
            default:
                break;
        }
    }
}

STATIC INT_T __ai_input_audio(TKL_AUDIO_FRAME_INFO_T *pframe)
{
    OPERATE_RET rt = OPRT_OK;
    UINT64_T   pts = 0;
    UINT64_T   timestamp = 0;

    if(ai_input_ctx.cfg.ai_trigger_mode != AI_TRIGGER_MODE_HOLD) {
        return ai_demo_vad_write((UINT8_T *)pframe->pbuf, pframe->used_size);
    } else if(ai_input_ctx.recorder_state != RECORDER_STATUS_PROC) {
        return 1;
    }

    if(pframe->pbuf == NULL || pframe->buf_size == 0) {
        return 1;
    }

    timestamp = pts = tal_system_get_millisecond();
    rt = tuya_ai_audio_input(timestamp, pts, (UINT8_T *)pframe->pbuf, pframe->buf_size, pframe->buf_size);
    if(rt != OPRT_OK) {
        PR_ERR("ai audio input failed %d", rt);
        return 1;
    }

    return 0;
}

STATIC INT_T __ai_input_video(TKL_VENC_FRAME_T *pframe)
{
    OPERATE_RET rt = OPRT_OK;
    UINT64_T   pts = 0;
    UINT64_T   timestamp = 0;

    if(ai_input_ctx.recorder_state != RECORDER_STATUS_PROC) {
        return 1;
    }

    if(pframe->pbuf == NULL || pframe->buf_size == 0) {
        return 1;
    }

    if (pframe->frametype != TKL_VIDEO_I_FRAME) {
        return 0;
    }

    if((pframe->timestamp == 0) || (pframe->pts == 0)) {
        timestamp = pts = tal_system_get_millisecond();
    } else {
        timestamp = pframe->timestamp;
        pts = pframe->pts;
    }

    rt = tuya_ai_video_input(timestamp, pts, (BYTE_T *)pframe->pbuf, pframe->buf_size, pframe->buf_size);
    if(rt != OPRT_OK) {
        PR_ERR("ai video input failed %d", rt);
        return 1;
    }

    return 0;
}

STATIC VOID __ai_input_vad_data_cb(UINT8_T *data, UINT_T len)
{
    OPERATE_RET rt = OPRT_OK;

    if((ai_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_FREE) ||
        (ai_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_WAKEUP)) {
        ai_demo_asr_write(data, len);
    }

    if(ai_input_ctx.vad_upload_enable) {
        rt = tuya_ai_audio_input(0, 0, data, len, len);
        if(rt != OPRT_OK) {
            PR_ERR("ai audio input failed %d", rt);
        }
    }
}

STATIC VOID __ai_input_vad_state_cb(VAD_STATE_E vad_state)
{
    STATIC SYS_TIME_T vad_start_time = 0;

    PR_DEBUG("====[vad] state: %d", vad_state);

    if(vad_state == VAD_STATE_ACTIVE) { // vad start
        if(ai_input_ctx.vad_upload_enable) {
            if((ai_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_FREE) || (FALSE == tuya_ai_output_is_playing())) {
                vad_start_time = tal_system_get_millisecond();
                if(ai_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_FREE) {
                    tuya_ai_input_start(FALSE);
                } else {
                    tuya_ai_input_start(TRUE);
                }
                ai_input_ctx.recorder_state = RECORDER_STATUS_PROC;
            }
        }
    } else if(vad_state == VAD_STATE_HOLDING) { // vad end
        if(ai_input_ctx.vad_upload_enable) {
            if((ai_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_FREE) || (FALSE == tuya_ai_output_is_playing())) {
                ai_input_ctx.recorder_state = RECORDER_STATUS_STOPPED;
                if(tuya_ai_output_is_playing() && ((MIN_VAD_ACTIVE_TIME + vad_start_time) > tal_system_get_millisecond())) {
                    PR_DEBUG("====[vad] hold time too short when playing, skip");
                    tuya_ai_agent_event(AI_EVENT_CHAT_BREAK, 0);
                } else {
                    tuya_ai_input_stop();
                }
            }
        }
    } else if(vad_state == VAD_STATE_TIMEOUT) {
        ai_input_ctx.recorder_state = RECORDER_STATUS_STOPPED;
        ai_input_ctx.vad_upload_enable = FALSE;

        // VAD检测超时后，非语音唤醒则立即关闭VAD，需要再次按键来唤醒VAD
        if((ai_input_ctx.cfg.ai_trigger_mode != AI_TRIGGER_MODE_FREE) &&
            (ai_input_ctx.cfg.ai_trigger_mode != AI_TRIGGER_MODE_WAKEUP)) {
            ai_demo_vad_stop();
        } else {
            // 此处再次start是为了防止VAD被异常关闭做的兜底
            ai_demo_vad_start();
        }
    }
}

STATIC VOID __ai_input_asr_cb(UINT32_T result)
{
    PR_DEBUG("====[asr] result: %d", result);

    if(!result) {
        return ;
    }

    if(!tuya_ai_client_is_ready()) {
        ai_demo_player_alert(AT_NETWORK_DISCONNECT);
        return ;
    }

    ai_demo_vad_stop();
    tuya_ai_output_stop(TRUE);
    tuya_ai_input_start(TRUE);

    tal_system_sleep(100);
    ai_demo_player_alert(ALART_TYPE_WAKEUP);

    tal_system_sleep(AI_DEMO_INPUT_DELAY);
    ai_demo_vad_start();
    ai_input_ctx.vad_upload_enable = TRUE;
}

STATIC OPERATE_RET __ai_video_dvp_init(VOID)
{
    OPERATE_RET rt = OPRT_OK;
    TKL_DISP_DEVICE_S video_lcd = {0};
    TKL_DISP_INFO_S video_disp_info = {0};

    // lcd
    video_disp_info.width = 320;
    video_disp_info.height = 480;
    video_disp_info.fps = 15;
    video_disp_info.format = TKL_DISP_PIXEL_FMT_RGB565;
    video_disp_info.rotation = TKL_DISP_ROTATION_0;

    video_disp_info.ll_ctrl.enable_lcd_pipeline = 0;

    video_disp_info.ll_ctrl.bl.io              = TUYA_GPIO_NUM_9;
    video_disp_info.ll_ctrl.bl.mode            = TKL_DISP_BL_GPIO;
    video_disp_info.ll_ctrl.bl.active_level    = TUYA_GPIO_LEVEL_HIGH;

    video_disp_info.ll_ctrl.spi.clk            = TUYA_GPIO_NUM_49;
    video_disp_info.ll_ctrl.spi.csx            = TUYA_GPIO_NUM_48;
    video_disp_info.ll_ctrl.spi.sda            = TUYA_GPIO_NUM_50;
    video_disp_info.ll_ctrl.spi.rst_mode       = TKL_DISP_GPIO_RESET;
    video_disp_info.ll_ctrl.spi.rst            = TUYA_GPIO_NUM_53;

    video_disp_info.ll_ctrl.power_ctrl_pin     = TUYA_GPIO_NUM_56;     // no lcd ldo
    video_disp_info.ll_ctrl.power_active_level = TUYA_GPIO_LEVEL_HIGH;
    video_disp_info.ll_ctrl.rgb_mode           = TKL_DISP_PIXEL_FMT_RGB565;

    video_disp_info.ll_ctrl.tp.tp_i2c_clk      = TUYA_GPIO_NUM_13;
    video_disp_info.ll_ctrl.tp.tp_i2c_sda      = TUYA_GPIO_NUM_15;
    video_disp_info.ll_ctrl.tp.tp_rst          = TUYA_GPIO_NUM_54;
    video_disp_info.ll_ctrl.tp.tp_intr         = TUYA_GPIO_NUM_55;

    video_disp_info.ll_ctrl.rst_pin = TUYA_GPIO_NUM_MAX;
    video_disp_info.ll_ctrl.dc_pin = TUYA_GPIO_NUM_MAX;

    video_disp_info.ll_ctrl.init_param         = NULL;

    // 拉高 lcd rst 引脚
    TUYA_GPIO_BASE_CFG_T gpio_cfg = {
        .direct = TUYA_GPIO_OUTPUT,
        .mode = TUYA_GPIO_PULLUP,
        .level = TUYA_GPIO_LEVEL_HIGH,
    };
    tkl_gpio_init(TUYA_GPIO_NUM_53, &gpio_cfg);
    tkl_gpio_write(TUYA_GPIO_NUM_53, 1);

    memset(video_disp_info.ll_ctrl.ic_name, 0, IC_NAME_LENGTH);
    int len = (IC_NAME_LENGTH < sizeof("T35P128CQ"))? IC_NAME_LENGTH: strlen("T35P128CQ");
    memcpy(video_disp_info.ll_ctrl.ic_name, "T35P128CQ", len);

    video_lcd.device_info = &video_disp_info;

    tkl_disp_init(&video_lcd, NULL);

    tkl_disp_set_brightness(NULL, 100);

    // dvp
    TKL_VI_CONFIG_T vi_config;
    TKL_VI_EXT_CONFIG_T ext_conf;

    ext_conf.type = TKL_VI_EXT_CONF_CAMERA;
    ext_conf.camera.camera_type = TKL_VI_CAMERA_TYPE_DVP;
    ext_conf.camera.fmt = TKL_CODEC_VIDEO_MJPEG;

    ext_conf.camera.power_pin = TUYA_GPIO_NUM_51;
    ext_conf.camera.active_level = TUYA_GPIO_LEVEL_HIGH;
    ext_conf.camera.i2c.clk = TUYA_GPIO_NUM_13;
    ext_conf.camera.i2c.sda = TUYA_GPIO_NUM_15;

    vi_config.isp.width = 480;
    vi_config.isp.height = 480;
    vi_config.isp.fps = 15;
    vi_config.pdata = &ext_conf;
    tkl_vi_init(&vi_config, 0);

    TKL_VENC_CONFIG_T h264_config = {0};
    h264_config.enable_h264_pipeline = 0;
    h264_config.put_cb = __ai_input_video;
    TUYA_CALL_ERR_RETURN(tkl_venc_init(0, &h264_config, 0));
    return rt;
}

static OPERATE_RET __ai_video_uvc_init(void)
{
    OPERATE_RET rt = OPRT_OK;
    TKL_DISP_DEVICE_S video_lcd = {0};
    TKL_DISP_INFO_S video_disp_info = {0};

    // lcd
    video_disp_info.width = 320;
    video_disp_info.height = 480;
    video_disp_info.fps = 15;
    video_disp_info.format = TKL_DISP_PIXEL_FMT_RGB565;
    video_disp_info.rotation = TKL_DISP_ROTATION_0;

    video_disp_info.ll_ctrl.enable_lcd_pipeline = 1;

    video_disp_info.ll_ctrl.bl.io              = TUYA_GPIO_NUM_9;
    video_disp_info.ll_ctrl.bl.mode            = TKL_DISP_BL_GPIO;
    video_disp_info.ll_ctrl.bl.active_level    = TUYA_GPIO_LEVEL_HIGH;

    video_disp_info.ll_ctrl.spi.clk            = TUYA_GPIO_NUM_49;
    video_disp_info.ll_ctrl.spi.csx            = TUYA_GPIO_NUM_48;
    video_disp_info.ll_ctrl.spi.sda            = TUYA_GPIO_NUM_50;
    video_disp_info.ll_ctrl.spi.rst_mode       = TKL_DISP_GPIO_RESET;
    video_disp_info.ll_ctrl.spi.rst            = TUYA_GPIO_NUM_53;

    video_disp_info.ll_ctrl.power_ctrl_pin     = TUYA_GPIO_NUM_56;     // no lcd ldo
    video_disp_info.ll_ctrl.power_active_level = TUYA_GPIO_LEVEL_HIGH;
    video_disp_info.ll_ctrl.rgb_mode           = TKL_DISP_PIXEL_FMT_RGB565;

    video_disp_info.ll_ctrl.tp.tp_i2c_clk      = TUYA_GPIO_NUM_13;
    video_disp_info.ll_ctrl.tp.tp_i2c_sda      = TUYA_GPIO_NUM_15;
    video_disp_info.ll_ctrl.tp.tp_rst          = TUYA_GPIO_NUM_54;
    video_disp_info.ll_ctrl.tp.tp_intr         = TUYA_GPIO_NUM_55;

    video_disp_info.ll_ctrl.rst_pin = TUYA_GPIO_NUM_MAX;
    video_disp_info.ll_ctrl.dc_pin = TUYA_GPIO_NUM_MAX;

    video_disp_info.ll_ctrl.init_param         = NULL;

    // 拉高 lcd rst 引脚
    TUYA_GPIO_BASE_CFG_T gpio_cfg = {
        .direct = TUYA_GPIO_OUTPUT,
        .mode = TUYA_GPIO_PULLUP,
        .level = TUYA_GPIO_LEVEL_HIGH,
    };
    tkl_gpio_init(TUYA_GPIO_NUM_53, &gpio_cfg);
    tkl_gpio_write(TUYA_GPIO_NUM_53, 1);

    memset(video_disp_info.ll_ctrl.ic_name, 0, IC_NAME_LENGTH);
    int len = (IC_NAME_LENGTH < sizeof("T35P128CQ"))? IC_NAME_LENGTH: strlen("T35P128CQ");
    memcpy(video_disp_info.ll_ctrl.ic_name, "T35P128CQ", len);

    video_lcd.device_info = &video_disp_info;

    tkl_disp_init(&video_lcd, NULL);

    tkl_disp_set_brightness(NULL, 100);

    // uvc
    TKL_VI_CONFIG_T vi_config;
    TKL_VI_EXT_CONFIG_T ext_conf;

    ext_conf.type = TKL_VI_EXT_CONF_CAMERA;
    ext_conf.camera.camera_type = TKL_VI_CAMERA_TYPE_UVC;
    ext_conf.camera.fmt = TKL_CODEC_VIDEO_MJPEG;
    ext_conf.camera.power_pin = TUYA_GPIO_NUM_28;
    ext_conf.camera.active_level = TUYA_GPIO_LEVEL_HIGH;
    vi_config.isp.width = 800;
    vi_config.isp.height = 480;
    vi_config.isp.fps = 15;
    vi_config.pdata = &ext_conf;
    tkl_vi_init(&vi_config, 0);

    TKL_VENC_CONFIG_T h264_config = {0};
    h264_config.enable_h264_pipeline = 1;
    h264_config.put_cb = __ai_input_video;
    TUYA_CALL_ERR_RETURN(tkl_venc_init(0, &h264_config, 0));
}

STATIC OPERATE_RET _ai_input_video_init(AI_DEMO_INPUT_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;
    // __ai_video_dvp_init(); // dvp
    __ai_video_uvc_init(); // uvc
    return rt;
}

STATIC OPERATE_RET _ai_input_audio_init(AI_DEMO_INPUT_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;
    TKL_AUDIO_CONFIG_T config = {0};

    config.enable = 1;
    config.ai_chn = 0;
    config.sample = AI_AUDIO_INPUT_SAMPLE_RATE;
    config.spk_sample = 16000;
    config.datebits = AI_AUDIO_INPUT_SAMPLE_BITS;
    config.channel = AI_AUDIO_INPUT_CHANNEL;
    config.codectype = TKL_CODEC_AUDIO_PCM;
    config.card = TKL_AUDIO_TYPE_BOARD;
    config.spk_gpio = cfg->spk_en_pin;
    config.spk_gpio_polarity = TUYA_GPIO_LEVEL_LOW;
    config.put_cb = __ai_input_audio;

    TUYA_CALL_ERR_RETURN(tkl_ai_init(&config, 0));
    TUYA_CALL_ERR_RETURN(tkl_ai_start(0, 0));

    return rt;
}

STATIC OPERATE_RET _ai_input_key_init(AI_DEMO_INPUT_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;

    if(cfg->ai_trigger_pin == TUYA_GPIO_NUM_MAX) {
        return OPRT_OK;
    }

    // init gpio
    TUYA_GPIO_BASE_CFG_T key_cfg = {
        .mode = TUYA_GPIO_PULLUP,
        .direct = TUYA_GPIO_INPUT,
        .level = TUYA_GPIO_LEVEL_HIGH
    };
    TUYA_CALL_ERR_LOG(tkl_gpio_init(cfg->ai_trigger_pin, &key_cfg));

    KEY_USER_DEF_S trigger_pin;
    trigger_pin.port                = cfg->ai_trigger_pin;
    trigger_pin.low_level_detect    = TRUE;
    trigger_pin.lp_tp               = LP_ONCE_TRIG;
    trigger_pin.long_key_time       = LONG_KEY_TIME;
    trigger_pin.seq_key_detect_time = 200;
    trigger_pin.call_back           = __ai_input_key;
    key_init(NULL, 0, 20);
    key_set_keep_time(60*1000);
    reg_proc_key(&trigger_pin);
    TUYA_CALL_ERR_LOG(tkl_gpio_irq_enable(cfg->ai_trigger_pin));

    return rt;
}

OPERATE_RET ai_demo_input_init(AI_DEMO_INPUT_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;

    memcpy(&ai_input_ctx.cfg, cfg, SIZEOF(AI_DEMO_INPUT_CFG_T));
    ai_input_ctx.recorder_state = RECORDER_STATUS_STOPPED;

    TUYA_CALL_ERR_RETURN(_ai_input_key_init(cfg));
    TUYA_CALL_ERR_RETURN(_ai_input_audio_init(cfg));
    // TUYA_CALL_ERR_RETURN(_ai_input_video_init(cfg));
    ai_demo_vad_set_pipe(__ai_input_vad_data_cb);
    ai_demo_vad_set_state_cb(__ai_input_vad_state_cb);

    AI_DEMO_ASR_CFG_T asr_cfg = {0};
    asr_cfg.asr_cb = __ai_input_asr_cb;
    TUYA_CALL_ERR_RETURN(ai_demo_asr_init(&asr_cfg));

    if((ai_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_FREE) ||
        (ai_input_ctx.cfg.ai_trigger_mode == AI_TRIGGER_MODE_WAKEUP)) {
        ai_demo_vad_start();
    }

    return rt;
}

AI_TRIGGER_MODE_E ai_demo_input_get_trigger_mode(VOID)
{
    return ai_input_ctx.cfg.ai_trigger_mode;
}
