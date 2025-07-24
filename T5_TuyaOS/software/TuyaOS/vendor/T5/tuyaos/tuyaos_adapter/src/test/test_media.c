/*
 * test_media.c
 * Copyright (C) 2024 cc <cc@tuya>
 *
 * Distributed under terms of the MIT license.
 */

#include "cli_tuya_test.h"

#if (CONFIG_CPU_INDEX == 0)
#include <os/os.h>
#include "media_app.h"
#include "media_evt.h"
#include "tkl_display.h"
#include "tkl_thread.h"
#include "tkl_audio.h"
#include "tkl_video_in.h"
#include "tkl_lvgl.h"
#include "tkl_semaphore.h"
#include "tkl_system.h"

#define DEV_CLOSED      0
#define DEV_OPEN        1

#define CAMERA_CONFIG_IDLE  0xff

char *__test_ic_name = NULL;
static TKL_DISP_DEVICE_S test_lcd;
static TKL_DISP_INFO_S test_disp_info;

static int current_camera = CAMERA_CONFIG_IDLE;

static volatile uint8_t rotate = 3;

static void __test_app_lcd_component(void);

static void __test_media_get_lcd_info(uint16_t *w, uint16_t *h)
{
    if (__test_ic_name == NULL) {
        bk_printf("%s not init lcd\r\n", __func__);
        return;
    }

    if (!os_strcmp(__test_ic_name, "st7701sn")) {
        *w = 480;
        *h = 854;
    } else if (!os_strcmp(__test_ic_name, "T50P181CQ")) {
        *w = 480;
        *h = 864;
    } else if (!os_strcmp(__test_ic_name, "T35P128CQ")) {
        *w = 320;
        *h = 480;
    } else if (!os_strcmp(__test_ic_name, "nv3047")) {
        *w = 480;
        *h = 272;
    }
    return;
}

static void __test_media_open_uvc(void)
{
    uint8_t uvc_status = 0xff;

    if (current_camera == TKL_VI_CAMERA_TYPE_UVC) {
        bk_printf("uvc already opened\r\n");
        return;
    } else if (current_camera != CAMERA_CONFIG_IDLE) {
        bk_printf("open uvc error, current camera : %d\r\n", current_camera);
        return;
    }

    TKL_VI_CONFIG_T vi_config;
    TKL_VI_EXT_CONFIG_T ext_conf;

    uvc_status = tkl_vi_get_status(UVC_CAMERA);
    if (uvc_status == 1) {
        bk_printf("uvc already opend\r\n");
        return;
    }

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

    current_camera = TKL_VI_CAMERA_TYPE_UVC;
}

static void __test_media_close_uvc(void)
{
    uint8_t uvc_status = 0xff;

    uvc_status = tkl_vi_get_status(UVC_CAMERA);
    if (uvc_status == 1) {
        tkl_vi_uninit(TKL_VI_CAMERA_TYPE_UVC);
        current_camera = CAMERA_CONFIG_IDLE;
        return;
    }
}

static void __test_media_open_dvp(void)
{
    uint8_t uvc_status = 0xff;
    TKL_VI_CONFIG_T vi_config;
    TKL_VI_EXT_CONFIG_T ext_conf;

    if (current_camera == TKL_VI_CAMERA_TYPE_DVP) {
        bk_printf("dvp already opened\r\n");
        return;
    } else if (current_camera != CAMERA_CONFIG_IDLE) {
        bk_printf("open dvp error, current camera : %d\r\n", current_camera);
        return;
    }

    uvc_status = tkl_vi_get_status(DVP_CAMERA);
    if (uvc_status == 1) {
        bk_printf("dvp already opend\r\n");
        return;
    }

    ext_conf.type = TKL_VI_EXT_CONF_CAMERA;
    ext_conf.camera.camera_type = TKL_VI_CAMERA_TYPE_DVP;
    ext_conf.camera.fmt = TKL_CODEC_VIDEO_MJPEG;

#if 0   // bk board
    ext_conf.camera.power_pin = TUYA_GPIO_NUM_28;
    ext_conf.camera.active_level = TUYA_GPIO_LEVEL_HIGH;
    ext_conf.camera.i2c.clk = TUYA_GPIO_NUM_0;
    ext_conf.camera.i2c.sda = TUYA_GPIO_NUM_1;

    vi_config.isp.width = 864;
    vi_config.isp.height = 480;
    vi_config.isp.fps = 25;
#else
    ext_conf.camera.power_pin = TUYA_GPIO_NUM_51;
    ext_conf.camera.active_level = TUYA_GPIO_LEVEL_HIGH;
    ext_conf.camera.i2c.clk = TUYA_GPIO_NUM_13;
    ext_conf.camera.i2c.sda = TUYA_GPIO_NUM_15;

    vi_config.isp.width = 480;
    vi_config.isp.height = 480;
    vi_config.isp.fps = 15;
#endif

    vi_config.pdata = &ext_conf;

    tkl_vi_init(&vi_config, 0);

    current_camera = TKL_VI_CAMERA_TYPE_DVP;
}

static void __test_media_close_dvp(void)
{
    uint8_t dvp_status = 0xff;

    dvp_status = tkl_vi_get_status(DVP_CAMERA);
    if (dvp_status == 1) {
        current_camera = CAMERA_CONFIG_IDLE;
        tkl_vi_uninit(TKL_VI_CAMERA_TYPE_DVP);
        return;
    }
}

static void __test_media_open_lcd(uint8_t pipeline)
{
    // memset(&test_lcd, 0, sizeof(TKL_DISP_DEVICE_S));
    // memset(&test_disp_info, 0, sizeof(TKL_DISP_INFO_S));

    __test_media_get_lcd_info(&test_disp_info.width, &test_disp_info.height);
    test_disp_info.fps = 15;
    test_disp_info.format = TKL_DISP_PIXEL_FMT_RGB565;
    // test_disp_info.rotation = TKL_DISP_ROTATION_270;
    test_disp_info.rotation = rotate;

    // TODO
    if (pipeline) {
        bk_printf("lcd enable pipeline\r\n");
    } else {
        bk_printf("lcd disable pipeline\r\n");
    }
    test_disp_info.ll_ctrl.enable_lcd_pipeline = pipeline;

    if (!os_strcmp(__test_ic_name, "st7701sn")) {
        test_disp_info.ll_ctrl.bl.io              = TUYA_GPIO_NUM_7;
        test_disp_info.ll_ctrl.bl.mode            = TKL_DISP_BL_GPIO;
        test_disp_info.ll_ctrl.bl.active_level    = TUYA_GPIO_LEVEL_HIGH;

        test_disp_info.ll_ctrl.spi.clk            = TUYA_GPIO_NUM_0;
        test_disp_info.ll_ctrl.spi.csx            = TUYA_GPIO_NUM_12;
        test_disp_info.ll_ctrl.spi.sda            = TUYA_GPIO_NUM_1;
        test_disp_info.ll_ctrl.spi.rst_mode       = TKL_DISP_POWERON_RESET;
        test_disp_info.ll_ctrl.spi.rst            = TUYA_GPIO_NUM_56;

        test_disp_info.ll_ctrl.power_ctrl_pin     = TUYA_GPIO_NUM_13;     // no lcd ldo
        test_disp_info.ll_ctrl.power_active_level = TUYA_GPIO_LEVEL_HIGH;
        test_disp_info.ll_ctrl.rgb_mode           = TKL_DISP_PIXEL_FMT_RGB565;

        test_disp_info.ll_ctrl.tp.tp_i2c_clk      = TUYA_GPIO_NUM_56;
        test_disp_info.ll_ctrl.tp.tp_i2c_sda      = TUYA_GPIO_NUM_56;
        test_disp_info.ll_ctrl.tp.tp_rst          = TUYA_GPIO_NUM_56;
        test_disp_info.ll_ctrl.tp.tp_intr         = TUYA_GPIO_NUM_56;

        test_disp_info.ll_ctrl.init_param         = NULL;
    } else if (!os_strcmp(__test_ic_name, "T50P181CQ")) {
        test_disp_info.ll_ctrl.bl.io              = TUYA_GPIO_NUM_36;
        test_disp_info.ll_ctrl.bl.mode            = TKL_DISP_BL_GPIO;
        test_disp_info.ll_ctrl.bl.active_level    = TUYA_GPIO_LEVEL_HIGH;

        test_disp_info.ll_ctrl.spi.clk            = TUYA_GPIO_NUM_35;
        test_disp_info.ll_ctrl.spi.csx            = TUYA_GPIO_NUM_34;
        test_disp_info.ll_ctrl.spi.sda            = TUYA_GPIO_NUM_32;
        test_disp_info.ll_ctrl.spi.rst_mode       = TKL_DISP_GPIO_RESET;
        test_disp_info.ll_ctrl.spi.rst            = TUYA_GPIO_NUM_28;

        test_disp_info.ll_ctrl.power_ctrl_pin     = TUYA_GPIO_NUM_56;     // no lcd ldo
        test_disp_info.ll_ctrl.power_active_level = TUYA_GPIO_LEVEL_HIGH;
        test_disp_info.ll_ctrl.rgb_mode           = TKL_DISP_PIXEL_FMT_RGB565;

        test_disp_info.ll_ctrl.tp.tp_i2c_clk      = TUYA_GPIO_NUM_13;
        test_disp_info.ll_ctrl.tp.tp_i2c_sda      = TUYA_GPIO_NUM_15;
        test_disp_info.ll_ctrl.tp.tp_rst          = TUYA_GPIO_NUM_27;
        test_disp_info.ll_ctrl.tp.tp_intr         = TUYA_GPIO_NUM_38;
    } else if (!os_strcmp(__test_ic_name, "T35P128CQ")) {
        test_disp_info.ll_ctrl.bl.io              = TUYA_GPIO_NUM_9;
        test_disp_info.ll_ctrl.bl.mode            = TKL_DISP_BL_GPIO;
        test_disp_info.ll_ctrl.bl.active_level    = TUYA_GPIO_LEVEL_HIGH;

        test_disp_info.ll_ctrl.spi.clk            = TUYA_GPIO_NUM_49;
        test_disp_info.ll_ctrl.spi.csx            = TUYA_GPIO_NUM_48;
        test_disp_info.ll_ctrl.spi.sda            = TUYA_GPIO_NUM_50;
        test_disp_info.ll_ctrl.spi.rst_mode       = TKL_DISP_GPIO_RESET;
        test_disp_info.ll_ctrl.spi.rst            = TUYA_GPIO_NUM_53;

        test_disp_info.ll_ctrl.power_ctrl_pin     = TUYA_GPIO_NUM_56;     // no lcd ldo
        test_disp_info.ll_ctrl.power_active_level = TUYA_GPIO_LEVEL_HIGH;
        test_disp_info.ll_ctrl.rgb_mode           = TKL_DISP_PIXEL_FMT_RGB565;

        test_disp_info.ll_ctrl.tp.tp_i2c_clk      = TUYA_GPIO_NUM_13;
        test_disp_info.ll_ctrl.tp.tp_i2c_sda      = TUYA_GPIO_NUM_15;
        test_disp_info.ll_ctrl.tp.tp_rst          = TUYA_GPIO_NUM_54;
        test_disp_info.ll_ctrl.tp.tp_intr         = TUYA_GPIO_NUM_55;

        test_disp_info.ll_ctrl.init_param         = NULL;

        // 拉高 lcd rst 引脚
        TUYA_GPIO_BASE_CFG_T gpio_cfg = {
            .direct = TUYA_GPIO_OUTPUT,
            .mode = TUYA_GPIO_PULLUP,
            .level = TUYA_GPIO_LEVEL_HIGH,
        };
        tkl_gpio_init(TUYA_GPIO_NUM_53, &gpio_cfg);
        tkl_gpio_write(TUYA_GPIO_NUM_53, 1);

    } else if (!os_strcmp(__test_ic_name, "nv3047")) {
        test_disp_info.fps = 30;
        test_disp_info.format = TKL_DISP_PIXEL_FMT_RGB888;
        test_disp_info.rotation = TKL_DISP_ROTATION_180;

        test_disp_info.ll_ctrl.bl.mode            = TKL_DISP_BL_GPIO;
        test_disp_info.ll_ctrl.bl.io              = TUYA_GPIO_NUM_32;            //屏幕背光的控制!
        test_disp_info.ll_ctrl.bl.active_level    = TUYA_GPIO_LEVEL_HIGH;
        test_disp_info.ll_ctrl.spi.clk            = TUYA_GPIO_NUM_MAX;
        test_disp_info.ll_ctrl.spi.csx            = TUYA_GPIO_NUM_MAX;
        test_disp_info.ll_ctrl.spi.sda            = TUYA_GPIO_NUM_MAX;
        test_disp_info.ll_ctrl.spi.rst_mode       = TUYA_GPIO_NUM_MAX;
        test_disp_info.ll_ctrl.spi.rst            = TUYA_GPIO_NUM_MAX;
        test_disp_info.ll_ctrl.power_ctrl_pin     = TUYA_GPIO_NUM_MAX;           //屏幕的电源控制脚!(屏幕没有电源控制脚,就配置成一个无效的脚)
        test_disp_info.ll_ctrl.power_active_level = TUYA_GPIO_LEVEL_HIGH;
        test_disp_info.ll_ctrl.rgb_mode           = TKL_DISP_PIXEL_FMT_RGB888;

        test_disp_info.ll_ctrl.tp.tp_i2c_clk = TUYA_GPIO_NUM_12;
        test_disp_info.ll_ctrl.tp.tp_i2c_sda = TUYA_GPIO_NUM_13;
        test_disp_info.ll_ctrl.tp.tp_rst = TUYA_GPIO_NUM_9;
        test_disp_info.ll_ctrl.tp.tp_intr = TUYA_GPIO_NUM_8;

        test_disp_info.ll_ctrl.init_param =NULL;//tdd_lcd_driver_query(TUYA_LCD_IC_NAME);
    } else if (!os_strcmp(__test_ic_name, "ty_t50p181cq")) {
        __test_app_lcd_component();
    }

    memset(test_disp_info.ll_ctrl.ic_name, 0, IC_NAME_LENGTH);
    int len = (IC_NAME_LENGTH < sizeof(__test_ic_name))? IC_NAME_LENGTH: strlen(__test_ic_name);
    memcpy(test_disp_info.ll_ctrl.ic_name, __test_ic_name, len);

    bk_printf("----- %d %s %s %d\r\n", len, __test_ic_name, test_disp_info.ll_ctrl.ic_name, rotate);

    test_lcd.device_info = &test_disp_info;

    tkl_disp_init(&test_lcd, NULL);

    tkl_disp_set_brightness(NULL, 100);
}

/**********************************  audio  **********************************/
#include "rb.h"
#include "FreeRTOS.h"
#include "task.h"
struct ringbuffer rb;

static TKL_SEM_HANDLE __test_audio_close_sem = NULL;
static TaskHandle_t __audio_play_thread = NULL;
static uint32_t __test_media_audio_running = 0;

#define TEST_AUDIO_SAMPLE_RATE  8000
#define TEST_AUDIO_SAMPLE_BITS  16

#define TEST_AUDIO_DELAY    10
#define TEST_AUDIO_DATA_LEN_PER_SECOND  (TEST_AUDIO_SAMPLE_RATE * TEST_AUDIO_SAMPLE_BITS / 8)

#define TEST_AUDIO_RB_SIZE   (200*1024)

static int __test_media_ai_ringbuffer(TKL_AUDIO_FRAME_INFO_T *pframe)
{
    rb_in(&rb, pframe->pbuf, pframe->buf_size);
    return pframe->buf_size;
}

static void __test_media_audio_play(void *arg)
{
    uint32_t len = 0;
    TKL_AUDIO_FRAME_INFO_T frame_info;
    struct ringbuffer *r = (struct ringbuffer *)arg;

    uint8_t *spk_buffer = tkl_system_psram_malloc(TEST_AUDIO_DATA_LEN_PER_SECOND);
    if (spk_buffer == NULL) {
        bk_printf("spk buffer malloc failed\r\n");
        return;
    }

    bk_printf("delay %ds, stream: %d\r\n", TEST_AUDIO_DELAY, TEST_AUDIO_DATA_LEN_PER_SECOND >> 10);
    tkl_system_sleep(TEST_AUDIO_DELAY * 10);

    __test_media_audio_running = 1;

    while (1) {
        if (rb_avail(r) >= TEST_AUDIO_DATA_LEN_PER_SECOND) {
            len = rb_out(r, spk_buffer, TEST_AUDIO_DATA_LEN_PER_SECOND);

            frame_info.pbuf = spk_buffer;
            frame_info.used_size = len;
            tkl_ao_put_frame(0, 0, NULL, &frame_info);
        } else {
            tkl_system_sleep(100);
        }
        if (!__test_media_audio_running) {
            bk_printf("exit audio thread\r\n");
            goto __test_audio_thread_end;
        }
    }

__test_audio_thread_end:
    tkl_system_psram_free(spk_buffer);
    spk_buffer = NULL;

    tkl_semaphore_post(__test_audio_close_sem);

    return;
}

static void __test_audio_init(TKL_FRAME_PUT_CB cb)
{
    TKL_AUDIO_CONFIG_T config ={0};
    config.enable = true;
    config.card = TKL_AUDIO_TYPE_BOARD;
    config.ai_chn = 0;
    config.sample = TEST_AUDIO_SAMPLE_RATE;     // sample
    config.datebits = TEST_AUDIO_SAMPLE_BITS;   // datebit
    config.channel = 1;                         // channel num
    config.codectype = TKL_CODEC_AUDIO_PCM;     // codec type
    config.fps = 25;                            // frame per second，suggest 25
    config.put_cb = cb;
    config.spk_gpio = 28;
    tkl_ai_init(&config, 1);

    tkl_ai_set_vol(0, 0, 50);

    tkl_ai_start(0,0);
}

static void __test_audio_deinit(void)
{
    tkl_ai_stop(0, 0);
    tkl_ai_uninit();
}

static void __test_media_open_audio(void)
{
    // 1s数据量： sample * databits / 8
    //          8k-16bit: 16k
    // 1，创建ringbuffer，初始化音频，创建线程
    // 2, 线程延时Ns后，读取ringbuffer并播放
    int ret = rb_init(&rb, TEST_AUDIO_RB_SIZE, 1);
    if (ret != 0) {
        bk_printf("audio rb malloc failed\r\n");
        return;
    }
    bk_printf("rb size: 0x%x\r\n", rb.size);

    xTaskCreate(__test_media_audio_play, "taudio", 4096, (void *)&rb, 5, &__audio_play_thread);

    __test_audio_init(__test_media_ai_ringbuffer);

    bk_printf("audio start\r\n", rb.size);
}

static void __test_media_close_audio(void)
{
    OPERATE_RET ret = tkl_semaphore_create_init(&__test_audio_close_sem, 0, 1);
    if (ret != OPRT_OK) {
        bk_printf("audio close failed, create semaphore fail, %d\r\n", __LINE__);
        return;
    }

    __test_audio_deinit();

    __test_media_audio_running = 0;
    tkl_semaphore_wait(__test_audio_close_sem, 5000);
    tkl_semaphore_release(__test_audio_close_sem);
    vTaskDelete(__audio_play_thread);

    rb_deinit(&rb);

    bk_printf("audio stop\r\n");
}

/**********************************  record  **********************************/
#include "tkl_fs.h"
#define MIC_RECORD_FILE     "mic_record.pcm"
const char *test_media_mount_point = "/sdcard";
static TaskHandle_t __audio_record_thread = NULL;

static TKL_SEM_HANDLE __test_mic_record_close_sem = NULL;
static uint32_t __test_media_mic_running = 0;

static void __test_media_audio_record(void *arg)
{
    uint32_t len = 0;
    TKL_AUDIO_FRAME_INFO_T frame_info;
    struct ringbuffer *r = (struct ringbuffer *)arg;
    char fp[64] = {'\0'};

    sprintf(fp, "%s/%s", test_media_mount_point, MIC_RECORD_FILE);

    tkl_fs_mount(test_media_mount_point, DEV_SDCARD);

    uint8_t *buffer = tkl_system_psram_malloc(TEST_AUDIO_DATA_LEN_PER_SECOND);
    if (buffer == NULL) {
        bk_printf("mic buffer malloc failed\r\n");
        return;
    }

    TUYA_FILE f = tkl_fopen(fp, "ab");
    if (f == NULL) {
        bk_printf("open %s failed\r\n", MIC_RECORD_FILE);
        tkl_system_psram_free(buffer);
        return;
    }
    bk_printf("file fd: %d\r\n", (int)f);

    __test_media_mic_running = 1;

    while (1) {
        if (rb_avail(r) >= TEST_AUDIO_DATA_LEN_PER_SECOND) {
            len = rb_out(r, buffer, TEST_AUDIO_DATA_LEN_PER_SECOND);
            tkl_fwrite(buffer, len, f);
            tkl_fsync((int)f);
            bk_printf("write %d to %s\r\n", len, fp);
        } else {
            tkl_system_sleep(100);
        }

        if (!__test_media_mic_running) {
            bk_printf("exit audio thread\r\n");
            goto __test_mic_thread_end;
        }
    }

__test_mic_thread_end:
    tkl_system_psram_free(buffer);
    buffer = NULL;

    tkl_semaphore_post(__test_mic_record_close_sem);

    return;
}

static void __test_media_open_mic_record(void)
{
    // 1s数据量： sample * databits / 8
    //          8k-16bit: 16k
    // 1，创建ringbuffer，初始化音频，创建线程
    // 2, 线程延时Ns后，读取ringbuffer并播放
    int ret = rb_init(&rb, TEST_AUDIO_RB_SIZE, 1);
    if (ret != 0) {
        bk_printf("audio rb malloc failed\r\n");
        return;
    }

    xTaskCreate(__test_media_audio_record, "tmic", 4096, (void *)&rb, 5, &__audio_record_thread);

    __test_audio_init(__test_media_ai_ringbuffer);

    bk_printf("mic record start\r\n");

    return;
}

static void __test_media_stop_mic_record(void)
{
    OPERATE_RET ret = tkl_semaphore_create_init(&__test_mic_record_close_sem, 0, 1);
    if (ret != OPRT_OK) {
        bk_printf("mic close failed, create semaphore fail, %d\r\n", __LINE__);
        return;
    }

    __test_audio_deinit();

    __test_media_mic_running = 0;
    tkl_semaphore_wait(__test_mic_record_close_sem, 5000);
    tkl_semaphore_release(__test_mic_record_close_sem);
    vTaskDelete(__audio_record_thread);

    rb_deinit(&rb);

    bk_printf("mic record stop\r\n");
}

/**********************************  spk play  **********************************/
static TaskHandle_t __audio_spk_play_thread = NULL;
static TKL_SEM_HANDLE __test_spk_play_close_sem = NULL;
static uint32_t __test_media_spk_running = 0;

static void __test_media_spk_play(void *arg)
{
    uint32_t len = 0;
    TKL_AUDIO_FRAME_INFO_T frame_info;
    char fp[64] = {'\0'};

    sprintf(fp, "%s/%s", test_media_mount_point, MIC_RECORD_FILE);

    tkl_fs_mount(test_media_mount_point, DEV_SDCARD);

    uint8_t *buffer = tkl_system_psram_malloc(TEST_AUDIO_DATA_LEN_PER_SECOND);
    if (buffer == NULL) {
        bk_printf("spk buffer malloc failed\r\n");
        return;
    }

    TUYA_FILE f = tkl_fopen(fp, "r");
    if (f == NULL) {
        bk_printf("open %s failed\r\n", MIC_RECORD_FILE);
        tkl_system_psram_free(buffer);
        return;
    }
    bk_printf("file fd: %d\r\n", (int)f);

    __test_media_spk_running = 1;
    while (1) {
        len = tkl_fread(buffer, TEST_AUDIO_DATA_LEN_PER_SECOND, f);

        frame_info.pbuf = buffer;
        frame_info.used_size = len;
        tkl_ao_put_frame(0, 0, NULL, &frame_info);

        if (!__test_media_spk_running) {
            bk_printf("exit audio thread\r\n");
            goto __test_spk_thread_end;
        }
    }

__test_spk_thread_end:

    tkl_fclose(f);

    tkl_system_psram_free(buffer);
    buffer = NULL;

    tkl_semaphore_post(__test_spk_play_close_sem);

    return;
}

static void __test_media_open_spk(void)
{
    __test_audio_init(__test_media_ai_ringbuffer);

    xTaskCreate(__test_media_spk_play, "tspk", 4096, NULL, 5, &__audio_spk_play_thread);

    bk_printf("spk start\r\n");

    return;
}

static void __test_media_stop_spk_play(void)
{
    OPERATE_RET ret = tkl_semaphore_create_init(&__test_spk_play_close_sem, 0, 1);
    if (ret != OPRT_OK) {
        bk_printf("mic close failed, create semaphore fail, %d\r\n", __LINE__);
        return;
    }

    __test_media_spk_running = 0;
    tkl_semaphore_wait(__test_spk_play_close_sem, 5000);
    tkl_semaphore_release(__test_spk_play_close_sem);
    vTaskDelete(__audio_spk_play_thread);

    __test_audio_deinit();

    bk_printf("spk play stop\r\n");
}

/**********************************  lvgl  **********************************/
void __attribute__((weak)) app_recv_lv_event(UCHAR_T *buf, UINT_T len, VOID *args)
{
    os_printf("%s , this function should be defined in app\r\n", __func__);
}

static void __test_media_open_lvgl(void)
{
    TKL_DISP_INFO_S lvgl_info;

    uint8_t stat = tkl_disp_get_lcd_state();
    if (!stat) {
        os_printf("open lcd first\r\n");
        return;
    }

    extern uint8_t tkl_lvgl_get_status(void);
    uint8_t lv_status = tkl_lvgl_get_status();
    if (lv_status) {
        os_printf("lvgl alerady opened\r\n");
        return;
    }

    memset(&lvgl_info, 0, sizeof(TKL_DISP_INFO_S));

    __test_media_get_lcd_info(&lvgl_info.width, &lvgl_info.height);
    os_printf("%s , %d %d\r\n", __func__, lvgl_info.width, lvgl_info.height);

    int len = (IC_NAME_LENGTH < strlen(__test_ic_name))? IC_NAME_LENGTH: strlen(__test_ic_name);
    memcpy(lvgl_info.ll_ctrl.ic_name, __test_ic_name, len);

    TKL_LVGL_CFG_T lv_cfg = {
        .recv_cb = app_recv_lv_event,
        .recv_arg = NULL,
    };
    tkl_lvgl_init(&lvgl_info, &lv_cfg);

    tkl_lvgl_start();
}

extern VOID __tuya_lcd_test_func(void);
static void __test_app_lcd_component(void)
{
    // __tuya_lcd_test_func();
}

/**********************************  h264  **********************************/
#include "tkl_video_enc.h"
#define H264_RECORD_FILE    "h264_record.h264"
#define TEST_H264_DATA_LEN_PER_FRAME  (256 * 1024)  // 实测数据，要根据摄像头设置
#define TEST_H264_FILE_SIZE_LIMITED     (4 * 1024 * 1024 * 1024 - 128 * 1024)
static uint32_t max_h264_frame = 0;
static TUYA_FILE h264_file;
static uint8_t *h264_buffer = NULL;
static TaskHandle_t __h264_record_thread = NULL;

static TKL_SEM_HANDLE __test_h264_close_sem = NULL;
static uint32_t __test_media_h264_running = 0;

static INT_T __h264_cb(TKL_VENC_FRAME_T *pframe)
{
    if (max_h264_frame < pframe->buf_size) {
        max_h264_frame = pframe->buf_size;
        bk_printf("%s, max frame size: %d\r\n", __func__, max_h264_frame);
    }

    if (__test_media_h264_running && h264_file) {
        tkl_fwrite(pframe->pbuf, pframe->buf_size, h264_file);
        tkl_fsync((int)h264_file);
    }

    INT64_T size = tkl_ftell(h264_file);
    if (size > TEST_H264_FILE_SIZE_LIMITED) {
        tkl_fclose(h264_file);

        char fp[64] = {'\0'};
        memset(fp, 0, 64);

        uint32_t tick = tkl_system_get_tick_count() & 0xffffffff;
        sprintf(fp, "%s/%u-%s", test_media_mount_point, tick, H264_RECORD_FILE);
        bk_printf("%s, open new file\r\n", __func__);

        h264_file = tkl_fopen(fp, "w+");
        if (h264_file == NULL) {
            bk_printf("open new failed\r\n");
            return;
        }
    }
}

static void __test_media_h264_record(void *arg)
{
    uint32_t len = 0;
    TKL_AUDIO_FRAME_INFO_T frame_info;
    char fp[64] = {'\0'};

    memset(fp, 0, 64);

    uint32_t tick = tkl_system_get_tick_count() & 0xffffffff;
    sprintf(fp, "%s/%u-%s", test_media_mount_point, tick, H264_RECORD_FILE);

    tkl_fs_mount(test_media_mount_point, DEV_SDCARD);

    h264_buffer = tkl_system_psram_malloc(TEST_H264_DATA_LEN_PER_FRAME);
    if (h264_buffer == NULL) {
        bk_printf("h264_buffer malloc failed\r\n");
        return;
    }

    h264_file = tkl_fopen(fp, "w+");
    if (h264_file == NULL) {
        bk_printf("open %s failed\r\n", H264_RECORD_FILE);
        tkl_system_psram_free(h264_buffer);
        return;
    }
    bk_printf("file %s fd: %d\r\n", fp, (int)h264_file);

    __test_media_h264_running = 1;
    while (1) {
        if (!__test_media_h264_running) {
            bk_printf("h264 ready to stop\r\n");
            goto __test_h264_thread_end;
        }
        tkl_system_sleep(100);
    }

__test_h264_thread_end:
    // 等待100ms，保证上一帧已经写入，且后续不再写文件
    tkl_system_sleep(100);

    tkl_system_psram_free(h264_buffer);
    h264_buffer = NULL;

    tkl_fclose(h264_file);

    tkl_semaphore_post(__test_h264_close_sem);
}

static void __test_media_open_h264(void)
{
    TKL_VENC_CONFIG_T h264_config;
    // TODO enable_h264_pipeline
    if (current_camera == TKL_VI_CAMERA_TYPE_UVC) {
        h264_config.enable_h264_pipeline = 1;
    } else if (current_camera == TKL_VI_CAMERA_TYPE_DVP) {
        h264_config.enable_h264_pipeline = 0;
    } else {
        bk_printf("open camera first\r\n");
        return;
    }
    h264_config.put_cb = __h264_cb;
    xTaskCreate(__test_media_h264_record, "h264", 4096, NULL, 5, &__h264_record_thread);
    tkl_system_sleep(300);
    tkl_venc_init(0, &h264_config, 0);
}

static void __test_media_close_h264(void)
{
    OPERATE_RET ret = tkl_semaphore_create_init(&__test_h264_close_sem, 0, 1);
    if (ret != OPRT_OK) {
        bk_printf("mic close failed, create semaphore fail, %d\r\n", __LINE__);
        return;
    }

    TKL_VENC_CONFIG_T h264_config;
    if (current_camera == TKL_VI_CAMERA_TYPE_UVC) {
        h264_config.enable_h264_pipeline = 1;
    } else if (current_camera == TKL_VI_CAMERA_TYPE_DVP) {
        h264_config.enable_h264_pipeline = 0;
    } else {
        bk_printf("open camera first\r\n");
        return;
    }
    tkl_venc_uninit(0, &h264_config);

    __test_media_h264_running = 0;
    tkl_semaphore_wait(__test_h264_close_sem, 5000);
    tkl_semaphore_release(__test_h264_close_sem);
    vTaskDelete(__h264_record_thread);
}

void cli_tuya_media_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
    if (argc < 2) {
        bk_printf("Usage: xmt open|close lvgl|uvc|lcd|h264|audio\r\n");
        return;
    }
    bk_printf("argc: %d\r\n cmd: ", argc);
    for (int i = 0; i < argc; i++) {
        bk_printf("%s ", argv[i]);
    }
    bk_printf("\r\n");

    uint32_t tick = xTaskGetTickCount();
    if (tick < 1000) {
        bk_printf("Wait startup complete, ignore\r\n");
        return;
    }

    if (!os_strcmp(argv[1], "set")) {
        if (!os_strcmp(argv[2], "T50P181CQ")) {
            __test_ic_name = "T50P181CQ";
        } else if (!os_strcmp(argv[2], "T35P128CQ")) {
            __test_ic_name = "T35P128CQ";
        } else if (!os_strcmp(argv[2], "st7701sn")) {
            __test_ic_name = "st7701sn";
        } else if (!os_strcmp(argv[2], "nv3047")) {
            __test_ic_name = "nv3047";
        } else {
            bk_printf("not support %s, use T50P181CQ or T35P128CQ or st7701sn", argv[2]);
            return;
        }
        bk_printf("set ic: %s\r\n", argv[2]);
        return;
    } else if (!os_strcmp(argv[1], "open")) {
        //lpmgr_register(TY_LP_KEEP_ALIVE);
        if (argc == 2) {
            bk_printf("no spec open parameter\r\n");
        } else if (!os_strcmp(argv[2], "uvc")) {
            __test_media_open_uvc();
        } else if (!os_strcmp(argv[2], "dvp")) {
            __test_media_open_dvp();
        } else if (!os_strcmp(argv[2], "lvgl")) {
            __test_media_open_lvgl();
        } else if (!os_strcmp(argv[2], "lcd")) {
            if (__test_ic_name == NULL) {
                bk_printf("set lcd name first\r\n");
                return;
            }
            if (argv[3] == NULL) {
                bk_printf("no spec pipeline\r\n");
                return;
            } else {
                if (!os_strcmp(argv[3], "0")) {
                    __test_media_open_lcd(0);
                } else if (!os_strcmp(argv[3], "1")) {
                    __test_media_open_lcd(1);
                } else {
                    bk_printf("parameter error\r\n");
                }
            }
        } else if (!os_strcmp(argv[2], "h264")) {
            __test_media_open_h264();
        } else if (!os_strcmp(argv[2], "audio")) {
            __test_media_open_audio();
        } else if (!os_strcmp(argv[2], "mic")) {
            __test_media_open_mic_record();
        } else if (!os_strcmp(argv[2], "spk")) {
            __test_media_open_spk();
        }
    } else if (!os_strcmp(argv[1], "close")) {
        if (argc == 2) {
            bk_printf("no spec close parameter\r\n");
        } else if (!os_strcmp(argv[2], "uvc")) {
            __test_media_close_uvc();
        } else if (!os_strcmp(argv[2], "dvp")) {
            __test_media_close_dvp();
        } else if (!os_strcmp(argv[2], "lvgl")) {
            tkl_lvgl_stop();
        } else if (!os_strcmp(argv[2], "lcd")) {
            tkl_disp_set_brightness(NULL, 0);
            tkl_disp_deinit(&test_lcd);
        } else if (!os_strcmp(argv[2], "audio")) {
            __test_media_close_audio();
        } else if (!os_strcmp(argv[2], "h264")) {
            __test_media_close_h264();
        }
        //lpmgr_unregister(TY_LP_KEEP_ALIVE);
    } else if (!os_strcmp(argv[1], "rotate")) {
        uint8_t stat = tkl_disp_get_lcd_state();
        if (stat) {
            rotate++;
            rotate %= 4;

            // media_send_msg_sync(EVENT_PIPELINE_SET_ROTATE_IND, rotate);
            tkl_disp_set_brightness(NULL, 0);
            tkl_disp_deinit(&test_lcd);
            tkl_system_sleep(200);
            __test_media_open_lcd(test_disp_info.ll_ctrl.enable_lcd_pipeline);
            bk_printf("set rotate: %d, %d\r\n", rotate, test_disp_info.ll_ctrl.enable_lcd_pipeline);
        } else {
            bk_printf("lcd not init\r\n");
        }
    } else if (!os_strcmp(argv[1], "ac")) {
        __test_app_lcd_component();
    } else {
        bk_printf("Usage: xmt rotate\r\n");
        bk_printf("       xmt set [lcd_name]\r\n");
        bk_printf("       xmt open|close lvgl|uvc|lcd|h264|audio\r\n");
    }
    return;
}

#endif // CONFIG_CPU_INDEX == 0



