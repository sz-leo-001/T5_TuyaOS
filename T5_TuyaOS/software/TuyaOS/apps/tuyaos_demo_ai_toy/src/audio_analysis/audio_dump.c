/**
* Copyright (C) by Tuya Inc                                                  
* All rights reserved                                                        
*
* @file audio_dump.c
* @brief audio dump mic/ref/aec
* @version 1.0
* @author linch
* @date 2025-06-02
*
*/

#include "tuya_device_cfg.h"
#include "tuya_cloud_types.h"
#include "audio_dump.h"
#include "tkl_memory.h"
#include "tal_uart.h"
#include "tkl_ipc.h"

#define AUDIO_DUMP_MIC          0
#define AUDIO_DUMP_REF          1
#define AUDIO_DUMP_AEC          2
#define AUDIO_DUMP_MAX          3

#define AUDIO_DUMP_BUF          1024*1024

typedef struct {
    uint8_t  *data;
    uint32_t  datalen;
} audio_dump_t;

static audio_dump_t audio_dump[AUDIO_DUMP_MAX];
static int audio_dump_flag = false;

void audio_dump_init(void);

void audio_dump_write(int type, uint8_t *data, uint16_t datalen)
{
#if ENABLE_AUDIO_ANALYSIS
    static int init = 0;
    if (!init) {
        audio_dump_init();
        init = 1;
        return;
    }

    if (!audio_dump_flag) {
        return;
    }

    if (type >= AUDIO_DUMP_MAX) {
        return;
    }

    if (audio_dump[type].datalen + datalen > AUDIO_DUMP_BUF) {
        return;
    }

    memcpy(audio_dump[type].data + audio_dump[type].datalen, data, datalen);
    audio_dump[type].datalen += datalen;
#endif // ENABLE_AUDIO_ANALYSIS
}

void audio_dump_enable(void)
{
    audio_dump_flag = true;
}

void audio_dump_disable(void)
{
    audio_dump_flag = false;
}

void audio_dump_reset(void)
{
    audio_dump[0].datalen = 0;
    audio_dump[1].datalen = 0;
    audio_dump[2].datalen = 0;
}

void audio_dump_with_uart(int type)
{
    bk_printf("audio_dump type[%d] len %d\r\n", type, audio_dump[type].datalen);

    tal_uart_write(TUYA_UART_NUM_0, audio_dump[type].data , audio_dump[type].datalen);

    audio_dump[type].datalen = 0;
}

//! TODO:
void audio_dump_with_net(int type)
{


}

// send audio test event to cpu0
extern TKL_IPC_HANDLE __ipc_handle[2];
void _audio_test_event(uint32_t event, uint32_t type, uint32_t freq)
{
    struct ipc_msg_s send_msg = {0}; 
    send_msg.type   = TKL_IPC_TYPE_AUDIO_TEST;
    send_msg.buf32[0] = event; 
    send_msg.buf32[1] = type;
    send_msg.buf32[2] = freq;

    tkl_ipc_send(__ipc_handle[0], (UINT8_T *)&send_msg, sizeof(send_msg));
    return;
}

void audio_play_bgm(int type, int freq)
{
    _audio_test_event(AUDIO_TEST_EVENT_PLAY_BGM, type, freq);
}

void audio_set_volume(int volume)
{
    if (volume < 0) {
        volume = 0;
    } else if (volume > 100) {
        volume = 100;
    }
    _audio_test_event(AUDIO_TEST_EVENT_SET_VOLUME, volume, 0);
}

//！ ao start
//！ ao stop
//！ ao reset
//！ ao dump 0
//！ ao dump 1
//！ ao dump 2
//！ ao bg 0
//！ ao bg 1 (ao bg 1 1000)
//！ ao bg 2
//！ ao volume 50
void audio_dump_exec(int argc, char *argv[])
{
    if (0 == strcmp(argv[1], "start")) {
        audio_dump_enable();
        bk_printf("audio_dump start\r\n");
    } else if (0 == strcmp(argv[1], "stop")) {
        audio_dump_disable();
        bk_printf("audio_dump stop\r\n");
    } else if (0 == strcmp(argv[1], "dump")) {
        audio_dump_with_uart(atoi(argv[2]));
        bk_printf("audio_dump, %d\r\n", atoi(argv[2]));
    } else if (0 == strcmp(argv[1], "reset")) {
        audio_dump_reset();
        bk_printf("audio_dump reset\r\n");
    } else if (0 == strcmp(argv[1], "bg")) {
        int freq = 0;
        if (argc > 3) {
            freq = atoi(argv[3]);
        }
        audio_play_bgm(atoi(argv[2]), freq);
        bk_printf("audio_dump play bgm %d\r\n", atoi(argv[2]));
    } else if (0 == strcmp(argv[1], "volume")) {
        audio_set_volume(atoi(argv[2]));
        bk_printf("audio_dump set volume %d\r\n", atoi(argv[2]));
    } else {
        bk_printf("audio_dump cmd error\r\n");
    }
}


int strsplit(char* input, int *argc, char *argv[])
{
    const char delimiter[] = " ";
    char *token = NULL;

    *argc = 0;
    // Get the first token
    token = strtok(input, delimiter);
    argv[(*argc)++] = token;
    bk_printf("token %s\r\n", token);
    // Iterate over tokens
    while (token != NULL) {
        // Get the next token
        token = strtok(NULL, delimiter);
        if (token) {
            argv[(*argc)++] = token;
        }
        if (*argc >= 10) {
            return OPRT_INDEX_OUT_OF_BOUND;
        }
    }

    return OPRT_OK;
}

void audio_dump_task(void *params)
{
    int     rt;

    TAL_UART_CFG_T cfg = {0};
    cfg.base_cfg.baudrate = 2000000;
    cfg.base_cfg.databits = TUYA_UART_DATA_LEN_8BIT;
    cfg.base_cfg.stopbits = TUYA_UART_STOP_LEN_1BIT;
    cfg.base_cfg.parity = TUYA_UART_PARITY_TYPE_NONE;
    cfg.rx_buffer_size = 256;
    cfg.open_mode = O_BLOCK;
    rt = tal_uart_init(TUYA_UART_NUM_0, &cfg);

    uint8_t ch;
    uint8_t buffer[255];
    uint8_t index = 0;
    int     argc;
    char   *argv[10];

    for (;;) {
        tal_uart_read(TUYA_UART_NUM_0, (UINT8_T*)&ch, 1);
        if (ch != '\r' && ch != '\n') {
            buffer[index++] = ch;
            continue;
        }
        buffer[index] = '\0';
        //! if '\r\n' is end of char, '\n' is need discard， so check index
        if (index && OPRT_OK == strsplit(buffer, &argc, argv)) {
            //! parse cmd
            if (0 == strcmp(argv[0], "ao")) {
                audio_dump_exec(argc, argv);
            }
        }
        index = 0;
    }
}

#include "tkl_thread.h"

STATIC TKL_THREAD_HANDLE audio_dump_handle = NULL;

void audio_dump_init(void)
{
    int i = 0;

    for (i = 0; i < AUDIO_DUMP_MAX; i++) {
        audio_dump[i].datalen = 0;
        audio_dump[i].data    = tkl_system_psram_malloc(AUDIO_DUMP_BUF);
    }

    tkl_thread_create_in_psram(&audio_dump_handle, "audio_dump", 1024 * 4, 4, audio_dump_task, NULL);
}
