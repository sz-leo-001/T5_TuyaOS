/**
 * @file ai_board_T5.c
 * @brief 
 * @version 0.1
 * @date 2025-03-24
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

#include "ai_audio_demo_cfg.h"
#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
#include "ai_board.h"
#include "tkl_video_in.h"
#include "ty_vad_app.h"
#include "../ai_audio_input.h"

STATIC VOID _vi_init(VOID)
{
    TKL_VI_CONFIG_T vi_config = {0};
    TKL_VI_EXT_CONFIG_T ext_conf = {0};

    ext_conf.type = TKL_VI_EXT_CONF_CAMERA;
    ext_conf.camera.camera_type = TKL_VI_CAMERA_TYPE_UVC;
    ext_conf.camera.fmt = TKL_CODEC_VIDEO_MJPEG;
    ext_conf.camera.power_pin = TUYA_GPIO_NUM_56;
    ext_conf.camera.active_level = TUYA_GPIO_LEVEL_HIGH;

    vi_config.isp.width = 864;
    vi_config.isp.height = 480;
    vi_config.isp.fps = 15;
    vi_config.pdata = &ext_conf;

    tkl_vi_init(&vi_config, 0);
}

STATIC VOID _vad_init(VOID)
{
    ty_vad_config_t vad_config = {0};

    memset(&vad_config, 0, sizeof(ty_vad_config_t));
    vad_config.start_threshold_ms = 300;
    vad_config.end_threshold_ms = 500;
    vad_config.silence_threshold_ms = 0;
    vad_config.sample_rate = AI_AUDIO_INPUT_SAMPLE_RATE;
    vad_config.channel = AI_AUDIO_INPUT_CHANNEL;
    vad_config.vad_frame_duration = 10;

    ty_vad_app_init(&vad_config);
}

OPERATE_RET ai_board_init_T5(AI_BOARD_CFG_T *cfg)
{
    _vi_init();

    if(cfg->vad) {
        _vad_init();
    }

    return OPRT_OK;
}

void tuya_gui_pause(void)
{
    //! TODO:
}

void tuya_gui_resume(void)
{
    //! TODO:

}

VOID_T tuya_gui_main(VOID_T)
{
    
}
#endif // AI_BOARD_TYPE_T5
