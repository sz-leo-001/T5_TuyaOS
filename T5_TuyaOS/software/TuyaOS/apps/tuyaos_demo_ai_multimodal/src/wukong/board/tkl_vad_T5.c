/**
 * @file tkl_vad_T5.c
 * @brief 
 * @version 0.1
 * @date 2025-04-24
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

#include "tkl_vad.h"

#if defined(ENABLE_EXT_RAM) && (ENABLE_EXT_RAM==1)
#include "ty_vad_app.h"

STATIC VOID (*on_vad_status_change)(TKL_VAD_STATUS_E vad_status) = NULL;

STATIC int __vad_status_change_cb(int vad_status)
{
    TKL_VAD_STATUS_E tkl_status = TKL_VAD_STATUS_IDLE;

    if (on_vad_status_change) {
        if (vad_status == TY_VAD_FLAG_VAD_START) {
            tkl_status = TKL_VAD_STATUS_ACTIVE;
        } else if (vad_status == TY_VAD_FLAG_VAD_END) {
            tkl_status = TKL_VAD_STATUS_UNACTIVE;
        }
        on_vad_status_change(tkl_status);
    }

    return OPRT_OK;
}

OPERATE_RET tkl_vad_init_T5(TKL_VAD_CFG_T *cfg)
{
    ty_vad_config_t vad_config = {0};

    memset(&vad_config, 0, sizeof(ty_vad_config_t));
    vad_config.silence_threshold_ms     = 0;
    vad_config.scale                    = 1.0;
    vad_config.sample_rate              = cfg->sample_rate;
    vad_config.channel                  = cfg->channel;
    vad_config.start_threshold_ms       = cfg->start_threshold_ms;
    vad_config.end_threshold_ms         = cfg->end_threshold_ms;
    vad_config.vad_frame_duration       = cfg->vad_frame_duration;
    vad_config.on_vad_status_change     = __vad_status_change_cb;
    ty_vad_app_init(&vad_config);

    on_vad_status_change = cfg->on_vad_status_change;

    return OPRT_OK;
}

OPERATE_RET tkl_vad_deinit_T5(VOID)
{
    return OPRT_OK;
}

OPERATE_RET tkl_vad_start_T5(VOID)
{
    ty_vad_app_start();
    return OPRT_OK;
}

OPERATE_RET tkl_vad_stop_T5(VOID)
{
    ty_vad_app_stop();
    return OPRT_OK;
}

OPERATE_RET tkl_vad_write_T5(UINT8_T *data, UINT_T len)
{
    ty_vad_frame_put(data, len);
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
#endif
