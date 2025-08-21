/*
 * tkl_audio.c
 * Copyright (C) 2024 cc <cc@tuya>
 *
 * Distributed under terms of the MIT license.
 */
#include "aud_intf.h"
#include "tkl_audio.h"
#include "tkl_semaphore.h"
#include "tkl_system.h"
#include "tkl_gpio.h"
#include "tkl_ipc.h"

// 驱动内部使用的是4
#define DRIVER_SPEAK_FIFO_FRAME_NUM 4


extern void tuya_multimedia_power_on(void);
static aud_intf_drv_setup_t aud_intf_drv_setup = DEFAULT_AUD_INTF_DRV_SETUP_CONFIG();
static aud_intf_voc_setup_t aud_voc_setup = DEFAULT_AUD_INTF_VOC_SETUP_CONFIG();
static aud_intf_mic_setup_t aud_intf_mic_setup = DEFAULT_AUD_INTF_MIC_SETUP_CONFIG();
static aud_intf_spk_setup_t aud_intf_spk_setup = DEFAULT_AUD_INTF_SPK_SETUP_CONFIG();
static aud_intf_work_mode_t aud_work_mode = AUD_INTF_WORK_MODE_NULL;

static TKL_AUDIO_TYPE_E current_card = TKL_AUDIO_TYPE_UAC;
static INT32_T board_spk_gpio;
static INT32_T board_spk_gpio_polarity;

TKL_FRAME_PUT_CB user_mic_cb = NULL;
TKL_FRAME_SPK_CB user_spk_cb = NULL;

extern void* tkl_system_psram_malloc(size_t size);
extern void tkl_system_psram_free(void* ptr);

typedef struct {
    bool mic_init;
    bool spk_init;
    bool mic_start;
    bool spk_start;
}AUIDO_INIT_T;

static AUIDO_INIT_T s_audio_init = {0,0};
static TKL_SEM_HANDLE s_spk_sem = NULL;
static uint8_t audio_status = 0xff;

static int __tkl_audio_mic_trans_callback(unsigned char *data, unsigned int len)
{
    if (user_mic_cb != NULL) {
        TKL_AUDIO_FRAME_INFO_T frame;
        frame.type = TKL_AUDIO_FRAME;
        frame.channel = TKL_AUDIO_CHANNEL_MONO;
        // frame.datebits = 16;
        if  (current_card == TKL_AUDIO_TYPE_UAC) {
            frame.sample = aud_voc_setup.samp_rate;
        }
        else {
            frame.sample = aud_intf_mic_setup.samp_rate;
        }

        frame.pbuf = (CHAR_T*)data;
        frame.buf_size = len;
        frame.used_size = len;
        frame.timestamp = -1;
        frame.pts = -1;
        user_mic_cb(&frame);
    }

    return len;
}

static int __tkl_audio_spk_trans_callback(unsigned int size)
{
    if (user_spk_cb) {
        user_spk_cb(size);
    }
}

static void __audio_connect_state_cb_handle(uint8_t state)
{
	os_printf("[--%s--] state: %d \n", __func__, state);
}

uint8_t tkl_ai_status(void)
{
    return audio_status;
}


/**
* @brief ai init
*
* @param[in] pconfig: audio config
* @param[in] count: count of pconfig
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_init(TKL_AUDIO_CONFIG_T *pconfig, INT32_T count)
{
    int ret;

    bk_printf("audio trace: %s %d\r\n", __func__, __LINE__);
    if (pconfig == NULL)
        return OPRT_INVALID_PARM;

    aud_voc_setup.aec_enable = 1;
    aud_voc_setup.mic2_disable = !pconfig->enable;
    if (pconfig->card == TKL_AUDIO_TYPE_UAC) {
        aud_voc_setup.data_type = AUD_INTF_VOC_DATA_TYPE_PCM;
        aud_voc_setup.spk_mode = AUD_DAC_WORK_MODE_SIGNAL_END;

        aud_voc_setup.mic_type = AUD_INTF_MIC_TYPE_UAC;
        aud_voc_setup.spk_type = AUD_INTF_SPK_TYPE_UAC;

        bk_printf("audio trace: %s %d\r\n", __func__, __LINE__);
    } else{
        aud_voc_setup.data_type = AUD_INTF_VOC_DATA_TYPE_PCM;
        aud_voc_setup.mic_mode = AUD_ADC_MODE_DIFFEN;
        aud_voc_setup.spk_mode = AUD_DAC_WORK_MODE_DIFFEN;
        aud_voc_setup.mic_gain = 0x2f;
        aud_voc_setup.spk_gain = 0x2f;
        aud_voc_setup.mic_type = AUD_INTF_MIC_TYPE_BOARD;
        aud_voc_setup.spk_type = AUD_INTF_SPK_TYPE_BOARD;
        bk_printf("audio trace: %s %d\r\n", __func__, __LINE__);
    }

    if (pconfig->enable) {
        if ((pconfig->sample != 8000) && (pconfig->sample != 16000)) {
            bk_printf("voice only support 8k/16k sample, set value %d\r\n", pconfig->sample);
            return -1;
        }
    }

    aud_voc_setup.samp_rate = pconfig->sample;
    if ((pconfig->spk_sample == 0) || (pconfig->enable)) {
        // enable置1,表示语音对讲，此时因AEC需要，mic跟spk的
        // 采样率需要相等
        aud_voc_setup.spk_samp_rate = pconfig->sample;
    } else {
        aud_voc_setup.spk_samp_rate = pconfig->spk_sample;
    }

    // add vad params set
    /*中低频率的能量阈值；默认写的3500；可以在这个基础上调整；比如想要过滤掉旁边的人声可以调大这个值；如果说麦克风增益调下了；
    那就需要把这个值也适当减小
    定标方式：可以通过每一帧打印aec->Sold[1]/100的结果看一下实际的产品表现进行参数合理设置*/

    #if CONFIG_DMIC_DUAL_NC_ALGRITHMS_OPEN
    // dual dmic config
    aud_voc_setup.aec_cfg.SPthr[0] = 350;  // 350: for dual dmic test
    #else
    // mono mic config
    aud_voc_setup.aec_cfg.SPthr[0] = 3500;
    #endif
    // 推荐几组配置，主要是设置vad启动的灵敏度
    /*
       case 1:  // start fast
             SPthr[1] = 40;
             SPthr[3] = 5;
             SPthr[4] = 6;
             break;
       case 2:
             SPthr[1] = 70;
             SPthr[3] = 5;
             SPthr[4] = 6;
             break;
       case 3:
             SPthr[1] = 90;
             SPthr[3] = 4;
             SPthr[4] = 5;
             break;
       case 4:
             SPthr[1] = 98;
             SPthr[3] = 3;
             SPthr[4] = 4;
             break;
       case 5:  // start slow
             SPthr[1] = 98;
             SPthr[3] = 2;
             SPthr[4] = 3;
             break;
    */
    /*对每帧数据有个打分，确认没有语言的话就是0分，确认大概率是语音的话分值就高些(7分左右)； 概率小的话介于0--7分之间；累计分数记作cnt*/
    /*目前spthr[1]默认写的20；跟vad开始触发有关；如果累计值cnt>spthr[1]就激活vad，默认参数最快3帧就能激活vad;
    往小调能更快的触发vad; 往大调能过滤较短的声音,但是调大比较多的话；等vad触发的时候，前面的数据有可能被覆盖了；
    所以需要把这个阈值设置的比较大的话，就需要比较大的buffer, 在一开始对话的时候对这个buffer预先填充一点数据，
    这样让所有数据整体延迟一点才行*/

    #if CONFIG_DMIC_DUAL_NC_ALGRITHMS_OPEN
    // dual dmic config
    //! 98 / 7 * 20 = 280ms
    aud_voc_setup.aec_cfg.SPthr[1] = 98;
    aud_voc_setup.aec_cfg.SPthr[3] = 3;
    aud_voc_setup.aec_cfg.SPthr[4] = 4;
    #else
    // mono mic config
    aud_voc_setup.aec_cfg.SPthr[1] = 98;
    aud_voc_setup.aec_cfg.SPthr[3] = 3;
    aud_voc_setup.aec_cfg.SPthr[4] = 4;
    #endif
    /*当没有检测到语音的时候；累加值cnt每帧会减1； spthr[5]是额外衰减的值，比如累计值cnt达到50后静音了；
    spthr[5]=1 最快需要25帧vad结束； spthr[5]=0最快需要50帧vad结束*/
    /*当cnt为0的时候认为是静音；spthr[2]是累计分值cnt的上限；默认设置的50；*/
    /*推荐几组配置，主要是设置vad结束判断窗
    case 1:  //stop fast
        SPthr[2] = 150;
        SPthr[5] = 9;
        break;
    case 2:
        SPthr[2] = 150;
        SPthr[5] = 5;
        break;
    case 3:
        SPthr[2] = 150;
        SPthr[5] = 3;
        break;
    case 4:
        SPthr[2] = 150;
        SPthr[5] = 2;
        break;
    case 5:
        SPthr[2] = 150;
        SPthr[5] = 1;
        break;
    case 6:
        SPthr[2] = 100;
        SPthr[5] = 0;
        break;
    case 7:
        SPthr[2] = 125;
        SPthr[5] = 0;
        break;
    case 8:  //stop slow
        SPthr[2] = 150;
        SPthr[5] = 0;
        break;
    */

    //! 150 / (5 + 1) * 20ms = 500ms
    aud_voc_setup.aec_cfg.SPthr[2] = 150;
    aud_voc_setup.aec_cfg.SPthr[5] = 5; /*0-16*/

    /*暂时无实际作用，只是为了检测到有短暂静音时候有个silence打印*/
    aud_voc_setup.aec_cfg.SPthr[6] = 320;
    aud_intf_drv_setup.aud_intf_tx_mic_data = __tkl_audio_mic_trans_callback;
    // aud_intf_drv_setup.aud_intf_rx_spk_data = __tkl_audio_spk_trans_callback;

    tkl_semaphore_create_init(&s_spk_sem,0,8);

    ret = bk_aud_intf_drv_init(&aud_intf_drv_setup);
    if (ret != BK_OK) {
        bk_printf("bk_aud_intf_drv_init fail, ret:%d\n", ret);
        goto error;
    }

    aud_work_mode = AUD_INTF_WORK_MODE_VOICE;
    ret = bk_aud_intf_set_mode(aud_work_mode);
    if (ret != BK_OK) {
        bk_printf("bk_aud_intf_set_mode fail, ret:%d\n", ret);
        goto error;
    }

    if (pconfig->card == TKL_AUDIO_TYPE_UAC) {
        /* uac recover connection */
        if (aud_voc_setup.mic_type == AUD_INTF_MIC_TYPE_UAC) {
            ret = bk_aud_intf_register_uac_connect_state_cb(__audio_connect_state_cb_handle);
            if (ret != BK_OK) {
                bk_printf("bk_aud_intf_register_uac_connect_state_cb fail, ret:%d\n", ret);
                goto error;
            }

            ret = bk_aud_intf_uac_auto_connect_ctrl(true);
            if (ret != BK_OK) {
                bk_printf("aud_tras_uac_auto_connect_ctrl fail, ret:%d\n", ret);
                goto error;
            }
        }

        ret = bk_aud_intf_voc_init(aud_voc_setup);
        if (ret != BK_OK) {
            bk_printf("bk_aud_intf_voc_init fail, ret:%d\n", ret);
            goto error;
        }

        s_audio_init.mic_init = true;
        s_audio_init.spk_init = true;
        s_audio_init.mic_start = false;
        s_audio_init.spk_start = false;

    } else if (pconfig->card == TKL_AUDIO_TYPE_BOARD) {

        bk_printf("audio trace: %s %d\r\n", __func__, __LINE__);
        ret = bk_aud_intf_voc_init(aud_voc_setup);
        if (ret != BK_ERR_AUD_INTF_OK) {
            os_printf("bk_aud_intf_voc_init fail, ret:%d \r\n", ret);
        } else {
            os_printf("bk_aud_intf_voc_init complete \r\n");
            s_audio_init.mic_init = true;
            s_audio_init.spk_init = true;
            s_audio_init.mic_start = false;
            s_audio_init.spk_start = false;
        }
    }
    if (pconfig->spk_gpio < 56) {
        board_spk_gpio = pconfig->spk_gpio;
        board_spk_gpio_polarity = pconfig->spk_gpio_polarity;
    }

    // 如果外设是uvc，判断连接状态，
    // 此处未连接的情况下，初始化成功，但是deinit时候会返回失败
    if (pconfig->card == TKL_AUDIO_TYPE_UAC) {
        int camera_status = 0;
        int count = 0;
        do
        {
            camera_status = media_app_get_usb_connect_status();
            if (camera_status) {
                break;
            }
            tkl_system_sleep(50);
        } while (count++ < 10);
        if (!camera_status) {
            bk_printf("uvc status error: %d\r\n", camera_status);
            goto error;
        }
    }
	user_spk_cb = pconfig->spk_cb;
    if (pconfig->put_cb != NULL) {
        // delay 500ms, 不上报开始500ms的数据，初始化阶段声音可能存在失真杂音
        // tkl_system_sleep(500);
        user_mic_cb = pconfig->put_cb;
    }

    current_card = pconfig->card;
    audio_status = 1;
    return OPRT_OK;

error:

    audio_status = 0;
    bk_aud_intf_voc_deinit();

    current_card = TKL_AUDIO_TYPE_UAC;
    aud_work_mode = AUD_INTF_WORK_MODE_NULL;
    bk_aud_intf_set_mode(AUD_INTF_WORK_MODE_NULL);
    bk_aud_intf_drv_deinit();
    if (s_spk_sem) {
        tkl_semaphore_release(s_spk_sem);
        s_spk_sem = NULL;
    }
    return OPRT_COM_ERROR;
}

/**
* @brief ai start
*
* @param[in] card: card number
* @param[in] chn: channel number
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_start(INT32_T card, TKL_AI_CHN_E chn)
{
    int ret;
    if(aud_work_mode == AUD_INTF_WORK_MODE_NULL) {
        bk_printf("tkl_ai_start fail, not init ,aud_work_mode:%d\n", aud_work_mode);
        return OPRT_COM_ERROR;
    }

    ret = bk_aud_intf_voc_start();
    if (ret != BK_OK) {
        bk_printf("bk_aud_intf_voc_start fail, ret:%d\n", ret);
        return OPRT_COM_ERROR;
    }

    if (current_card == TKL_AUDIO_TYPE_BOARD) {
        TUYA_GPIO_BASE_CFG_T cfg;
        cfg.direct = TUYA_GPIO_OUTPUT;
        if (board_spk_gpio_polarity == 0) {
            cfg.mode = TUYA_GPIO_PULLUP;
            cfg.level = TUYA_GPIO_LEVEL_HIGH;
        }
        else if (board_spk_gpio_polarity == 1) {
            cfg.mode = TUYA_GPIO_PULLDOWN;
            cfg.level = TUYA_GPIO_LEVEL_LOW;
        }

        tkl_gpio_init(board_spk_gpio, &cfg);
    }

    s_audio_init.spk_start = true;
    s_audio_init.mic_start = true;

    return OPRT_OK;
}


/**
* @brief ai set mic volume
*
* @param[in] card: card number
* @param[in] chn: channel number
* @param[in] vol: mic volume,[0, 100]
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_set_vol(INT32_T card, TKL_AI_CHN_E chn, INT32_T vol)
{
    if (!s_audio_init.mic_init) {
        return OPRT_RESOURCE_NOT_READY;
    }

    if (vol == 0) {
        // 如果音量为0，关闭PA，不输出信号到喇叭
        if (board_spk_gpio_polarity == 0)
            tkl_gpio_write(board_spk_gpio, 1);
        else
            tkl_gpio_write(board_spk_gpio, 0);
        return 0;
    } else {
        uint32_t volume = 0;
        volume =(uint32_t)(vol * 0x3F / 100);
        return bk_aud_intf_set_mic_gain(volume);
    }
}


/**
* @brief ai get frame
*
* @param[in] card: card number
* @param[in] chn: channel number
* @param[out] pframe: audio frame, pframe->pbuf allocated by upper layer application
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_get_frame(INT32_T card, TKL_AI_CHN_E chn, TKL_AUDIO_FRAME_INFO_T *pframe)
{
    return OPRT_NOT_SUPPORTED;
}


/**
* @brief ai set vqe param
*
* @param[in] card: card number
* @param[in] chn: channel number
* @param[in] type: vqe type
* @param[in] pparam: vqe param
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_set_vqe(INT32_T card, TKL_AI_CHN_E chn, TKL_AUDIO_VQE_TYPE_E type, TKL_AUDIO_VQE_PARAM_T *pparam)
{
    OPERATE_RET ret = OPRT_NOT_SUPPORTED;
    if (card == TKL_AUDIO_TYPE_UAC && type == TKL_AUDIO_VQE_AEC) {
        ret = bk_aud_intf_voc_aec_ctrl(pparam->enable);
    }

    return ret;
}


/**
* @brief ai get vqe param
*
* @param[in] card: card number
* @param[in] chn: channel number
* @param[in] type: vqe type
* @param[out] pparam: vqe param
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_get_vqe(INT32_T card, TKL_AI_CHN_E chn, TKL_AUDIO_VQE_TYPE_E type, TKL_AUDIO_VQE_PARAM_T *pparam)
{
    return OPRT_NOT_SUPPORTED;
}


/**
* @brief ai stop
*
* @param[in] card: card number
* @param[in] chn: channel number
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_stop(INT32_T card, TKL_AI_CHN_E chn)
{
    int ret;
    if(aud_work_mode == AUD_INTF_WORK_MODE_NULL) {
        bk_printf("bk_aud_intf_voc_stop fail, not init ,aud_work_mode:%d\n", aud_work_mode);
        return OPRT_COM_ERROR;
    }

    if (current_card == TKL_AUDIO_TYPE_UAC) {
        if  (!s_audio_init.mic_start) {
            return OPRT_OK;
        }
        ret = bk_aud_intf_voc_stop();
        if (ret != BK_OK) {
            bk_printf("bk_aud_intf_voc_stop fail, ret:%d\n", ret);
            return OPRT_COM_ERROR;
        }
        s_audio_init.mic_start = false;
        s_audio_init.spk_start = false;
    } else if (current_card == TKL_AUDIO_TYPE_BOARD) {
        if (board_spk_gpio_polarity == 0)
            tkl_gpio_write(board_spk_gpio, 0);
        else
            tkl_gpio_write(board_spk_gpio, 1);

        // ret = bk_aud_intf_mic_deinit();
        ret = bk_aud_intf_voc_stop();
        if (ret != BK_OK) {
            bk_printf("bk_aud_intf_mic_stop fail, ret:%d\n", ret);
            return OPRT_COM_ERROR;
        }
        s_audio_init.mic_start = false;
        s_audio_init.spk_start = false;
        return ret;
    }
    return OPRT_OK;
}


/**
* @brief ai uninit
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_uninit(VOID)
{
    int ret = OPRT_OK;

    if (!s_audio_init.mic_init) {
        return OPRT_OK;
    }

    ret = bk_aud_intf_voc_deinit();
    if (ret == BK_OK) {
        s_audio_init.mic_init = false;
        s_audio_init.spk_init = false;
    }

    aud_work_mode = AUD_INTF_WORK_MODE_NULL;
    bk_aud_intf_set_mode(aud_work_mode);
    bk_aud_intf_drv_deinit();
    // current_card = TKL_AUDIO_TYPE_UAC;
    if (s_spk_sem) {
        tkl_semaphore_release(s_spk_sem);
        s_spk_sem = NULL;
    }
    s_audio_init.mic_start = false;
    s_audio_init.spk_start = false;

    bk_printf("------ [%s %d]\r\n", __func__, __LINE__);
    audio_status = 0;
    return ret;
}

/**
* @param[in] count: config count
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ao_init(TKL_AUDIO_CONFIG_T *pconfig, INT32_T count, VOID **handle)
{
    int ret = OPRT_NOT_SUPPORTED;
    if (s_audio_init.spk_init) {
        *handle = (void *)1;
        return OPRT_OK;
    }

    return ret;
}


/**
* @brief ao start
*
* @param[in] card: card number
* @param[in] chn: channel number
* @param[out] handle: handle of start
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ao_start(INT32_T card, TKL_AO_CHN_E chn, VOID *handle)
{
    int ret = OPRT_RESOURCE_NOT_READY;
    if (s_audio_init.spk_start) {
        return OPRT_OK;
    }

    return ret;
}


/**
* @brief ao set volume
*
* @param[in] card: card number
* @param[in] chn: channel number
* @param[in] vol: mic volume,[0, 100]
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ao_set_vol(INT32_T card, TKL_AO_CHN_E chn, VOID *handle, INT32_T vol)
{
    int ret = OPRT_OK;
    if (!s_audio_init.spk_init) {
        return OPRT_RESOURCE_NOT_READY;
    }
    uint32_t volume = 0;
    if (card == TKL_AUDIO_TYPE_BOARD) {
        // 重新映射音量范围
        uint32_t new_vol;
        if (vol <= 30) {
            // 0-30% 映射到 0-50%
            vol = vol * 50 / 30;
        } else {
            // 30-100% 映射到 50-70%
            vol = 50 + (vol - 30) * 20 / 70;
        }
        volume =(uint32_t)(vol * 0x3F / 100) ;
    }
    else {
        volume = (vol);
    }

    ret = bk_aud_intf_set_spk_gain(volume);
    aud_intf_spk_setup.spk_gain = volume;
    return ret;
}


/**
* @brief ao get volume
*
* @param[in] card: card number
* @param[in] chn: channel number
* @param[in] vol: mic volume,[0, 100]
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ao_get_vol(INT32_T card, TKL_AO_CHN_E chn, VOID *handle, INT32_T *vol)
{
    if (!s_audio_init.spk_init) {
        return OPRT_RESOURCE_NOT_READY;
    }
    if (card == TKL_AUDIO_TYPE_BOARD) {
        *vol = (aud_intf_spk_setup.spk_gain * 100) / 0x3F;
    }
    else {
        *vol = aud_intf_spk_setup.spk_gain;
    }
    return OPRT_OK;
}


/**
* @brief ao output frame
*
* @param[in] card: card number
* @param[in] chn: channel number
* @param[in] handle: handle of start
* @param[in] pframe: output frame
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ao_put_frame(INT32_T card, TKL_AO_CHN_E chn, VOID *handle, TKL_AUDIO_FRAME_INFO_T *pframe)
{
    OPERATE_RET ret;
    // buf_ring_put_data(pframe->pbuf, pframe->buf_size, pframe->codectype);
    if (pframe == NULL) {
        return OPRT_INVALID_PARM;
    }
    if (!s_audio_init.spk_init || !s_audio_init.spk_start) {
        return OPRT_RESOURCE_NOT_READY;
    }
    if (aud_intf_spk_setup.spk_gain == 0) {
        return OPRT_OK;
    }
    int spk_ringbuf_size = aud_intf_spk_setup.frame_size * DRIVER_SPEAK_FIFO_FRAME_NUM;
    int offset = 0; // 偏移量
    int remaining_size = pframe->used_size; // 剩余数据大小

    // 分段调用 bk_aud_intf_write_spk_data
    while (remaining_size > 0) {
        // 计算当前要写入的数据大小
        int chunk_size = (remaining_size > spk_ringbuf_size) ? spk_ringbuf_size : remaining_size;

write_spk_retry:
        // 调用写数据函数
        ret = bk_aud_intf_write_spk_data((uint8_t*)(pframe->pbuf + offset), chunk_size);
        // ret = tkl_semaphore_wait(s_spk_sem, 1000);
        if (ret == BK_ERR_BUSY) {
            tkl_system_sleep(10);
            goto write_spk_retry;
        }

        if (ret != OPRT_OK) {
            os_printf("audio intf spk semaphore wait fail, ret:%d \r\n", ret);
            return ret;
        }
        // 更新偏移量和剩余大小
        offset += chunk_size;
        remaining_size -= chunk_size;
    }

    return OPRT_OK;
}

/**
* @brief clear speaker buffer
*
* @param[in] card: card number
* @param[in] chn: channel number
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ao_clear_buffer(INT32_T card, TKL_AO_CHN_E chn)
{
    extern bk_err_t bk_aud_intf_clean_spk_data(void);
    bk_aud_intf_clean_spk_data();
    return OPRT_OK;
}


/**
* @brief ao stop
*
* @param[in] card: card number
* @param[in] chn: channel number
* @param[in] handle: handle of start
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ao_stop(INT32_T card, TKL_AO_CHN_E chn, VOID *handle)
{
    int ret = OPRT_NOT_SUPPORTED;
    if (!s_audio_init.spk_start) {
        return OPRT_OK;
    }

    if(aud_work_mode == AUD_INTF_WORK_MODE_NULL) {
        bk_printf("bk_aud_intf_voc_stop 0 fail, not init ,aud_work_mode:%d\n", aud_work_mode);
        return OPRT_COM_ERROR;
    }
    if (card != TKL_AUDIO_TYPE_BOARD) {
        if (s_audio_init.spk_start) {
            ret = bk_aud_intf_voc_stop();
            if (ret != BK_ERR_AUD_INTF_OK) {
                os_printf("audio intf spk stop fail, ret:%d \r\n", ret);
                return ret;
            }
            s_audio_init.spk_start = false;
        }
        ret = OPRT_OK;
    }
    return ret;
}


/**
* @brief ao uninit
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ao_uninit(VOID *handle)
{
    if  (!s_audio_init.spk_init) {
        return OPRT_OK;
    }
    int ret = OPRT_NOT_SUPPORTED;
    if (current_card == TKL_AUDIO_TYPE_BOARD) {
        // ret = bk_aud_intf_mic_deinit();
        ret  = bk_aud_intf_spk_deinit();
        if (ret != BK_ERR_AUD_INTF_OK) {
            os_printf("bk_aud_intf_spk_deinit fail, ret:%d \r\n", ret);
            return ret;
        }
    }
    if (s_spk_sem) {
        tkl_semaphore_release(s_spk_sem);
        s_spk_sem = NULL;
    }
    s_audio_init.spk_init = false;
    s_audio_init.spk_start = false;
    ret = OPRT_OK;
    return ret;
}


/**
* @brief audio input detect start
*
* @param[in] card: card number
* @param[in] type: detect type
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_detect_start(INT32_T card, TKL_MEDIA_DETECT_TYPE_E type)
{
    return OPRT_NOT_SUPPORTED;
}


/**
* @brief audio input detect stop
*
* @param[in] card: card number
* @param[in] type: detect type
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_detect_stop(INT32_T card, TKL_MEDIA_DETECT_TYPE_E type)
{
    return OPRT_NOT_SUPPORTED;
}


/**
* @brief audio detect get result
*
* @param[in] card: card number
* @param[in] type: detect type
* @param[out] presult: audio detect result
*
* @return OPRT_OK on success. Others on error, please refer to tkl_error_code.h
*/
OPERATE_RET tkl_ai_detect_get_result(INT32_T card, TKL_MEDIA_DETECT_TYPE_E type, TKL_AUDIO_DETECT_RESULT_T *presult)
{
    return OPRT_NOT_SUPPORTED;
}

/**
 * @brief test audio
 *
 * @param cb
 * @param args
 * @return OPERATE_RET
 */

STATIC TKL_AUDIO_IPC_EVENT_CB tuya_ipc_audio_cb;
STATIC VOID *tuya_ipc_audio_args;
OPERATE_RET tkl_audio_test_init(TKL_AUDIO_IPC_EVENT_CB cb, void *args)
{
    tuya_ipc_audio_cb     = cb;
    tuya_ipc_audio_args   = args;

    return OPRT_OK;
}

OPERATE_RET tkl_audio_ipc_func_cb(TKL_IPC_HANDLE handle, UINT8_T *buf, UINT32_T buf_len)
{
    if (tuya_ipc_audio_cb) {
        tuya_ipc_audio_cb(buf, buf_len, tuya_ipc_audio_args);
    }
    return OPRT_OK;
}

OPERATE_RET tkl_ai_alg_para_set(TKL_AUDIO_ALG_TYPE type, VOID *para)
{
    bk_err_t ret = OPRT_NOT_SUPPORTED;
    switch (type) {
    case TKL_AUDIO_ALG_AEC_INIT_FLAG:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_INIT_FLAG, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_EC_DEPTH:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_EC_DEPTH, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_MIC_DELAY:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_MIC_DELAY, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_REF_SCALE:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_REF_SCALE, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_VOICE_VOL:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_VOICE_VOL, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_TXRX_THR:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_TXRX_THR, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_TXRX_FLR:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_TXRX_FLR, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_NS_LEVEL:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_NS_LEVEL, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_NS_PARA:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_NS_PARA, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_DRC:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_AEC_DRC, *(uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_VAD_SPTHR:
        ret = bk_aud_intf_set_aec_para(AUD_INTF_VOC_VAD_SPTHR, *(uint32_t *)para);
        break;
    default:
        ret = OPRT_NOT_SUPPORTED;
        break;
    }
    return ret;
}

OPERATE_RET tkl_ai_alg_para_get(TKL_AUDIO_ALG_TYPE type, VOID *para)
{
    bk_err_t ret = OPRT_NOT_SUPPORTED;
    switch (type) {
    case TKL_AUDIO_ALG_AEC_INIT_FLAG:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_INIT_FLAG, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_EC_DEPTH:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_EC_DEPTH, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_MIC_DELAY:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_MIC_DELAY, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_REF_SCALE:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_REF_SCALE, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_VOICE_VOL:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_VOICE_VOL, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_TXRX_THR:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_TXRX_THR, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_TXRX_FLR:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_TXRX_FLR, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_NS_LEVEL:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_NS_LEVEL, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_NS_PARA:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_NS_PARA, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_AEC_DRC:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_AEC_DRC, (uint32_t *)para);
        break;
    case TKL_AUDIO_ALG_VAD_SPTHR:
        ret = bk_aud_intf_get_aec_para(AUD_INTF_VOC_VAD_SPTHR, (uint32_t *)para);
        break;
    default:
        ret = OPRT_NOT_SUPPORTED;
        break;
    }
    return ret;
}

OPERATE_RET tkl_ai_alg_para_dump(VOID)
{
    return bk_aud_intf_dump_aec_para();
}
