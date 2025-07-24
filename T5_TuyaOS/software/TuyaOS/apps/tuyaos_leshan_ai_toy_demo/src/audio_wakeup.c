#include "tkl_asr.h"
#include "tkl_queue.h"
#include "tkl_ipc.h"
#include "tkl_thread.h"
#include "tkl_video_in.h"
#include "tkl_memory.h"
#include "tkl_system.h"

#define TUYA_ENABLE_ASR_UART_DUMP 0

#define RAW_READ_SIZE    (960)

typedef struct {
    uint8_t type;
    int len;
    char *data;
} asr_msg_data_t;


static TKL_QUEUE_HANDLE asr_msg_queue;


VOID_T asr_cpu1_event(VOID *buf, UINT_T len, VOID *args)
{
    OPERATE_RET  rt;
    struct ipc_msg_s *send_msg = (struct ipc_msg_s *)buf;

    asr_msg_data_t msg_data;

    memcpy(&msg_data, &send_msg->buf[0], sizeof(asr_msg_data_t));

    if (msg_data.type == 1) {
        void *p_buff = (void *)tkl_system_psram_malloc(msg_data.len);
        if (p_buff != NULL) {
            memset(p_buff, 0, msg_data.len);
            *(void **)msg_data.data = p_buff;
        }
    } else {
        rt = tkl_queue_post(asr_msg_queue, &msg_data, 0);
        if (rt != OPRT_OK) {
            bk_printf("tkl_queue_post failed %d\n", rt);
        }
    }
}

void *tuya_asr_malloc(UINT_T buf_len)
{
    struct ipc_msg_s send_msg;

    asr_msg_data_t msg_data;

    VOID *buff = NULL;

    msg_data.type = 1;
    msg_data.len  = buf_len;
    msg_data.data = &buff;

    send_msg.type = TKL_IPC_TYPE_ASR;
    memcpy(&send_msg.buf[0], &msg_data, sizeof(asr_msg_data_t));

    tkl_asr_send((UINT8_T *)&send_msg, sizeof(send_msg));

    return buff;
}

OPERATE_RET tuya_asr_msg(char *msg, int len)
{
    struct ipc_msg_s send_msg = {0};
    char *p_msg_bak = NULL;
 
    p_msg_bak = tuya_asr_malloc(len + 1);
    if(NULL == p_msg_bak) {
        return OPRT_MALLOC_FAILED;
    }
    memset(p_msg_bak, 0x00, len + 1);
    memcpy(p_msg_bak, msg, len);

    asr_msg_data_t msg_data;
 
    memset(&msg_data, 0, sizeof(asr_msg_data_t));
    msg_data.data = p_msg_bak;
    msg_data.len  = len;
    msg_data.type = 0;
 
    send_msg.type = TKL_IPC_TYPE_ASR;
    memcpy(&send_msg.buf[0], &msg_data, sizeof(asr_msg_data_t));
 
    return tkl_asr_send((UINT8_T *)&send_msg, sizeof(send_msg));
}

OPERATE_RET tuya_asr_event(uint8_t event)
{
    struct ipc_msg_s send_msg = {0};
 
    send_msg.type   = TKL_IPC_TYPE_ASR;
    send_msg.buf[0] = event; 

    return tkl_asr_send((UINT8_T *)&send_msg, sizeof(send_msg));
}

#if TUYA_ENABLE_ASR_UART_DUMP    

#include "tkl_uart.h"
#include "tuya_cloud_types.h"

static bool uart_init_flag = 0;

void uart_init(uint32_t baudrate)
{
    TUYA_UART_BASE_CFG_T base_cfg = {
        .baudrate = baudrate, 
        .parity   = TUYA_UART_PARITY_TYPE_NONE,
        .databits = TUYA_UART_DATA_LEN_8BIT,
        .stopbits = TUYA_UART_STOP_LEN_1BIT,
        .flowctrl = TUYA_UART_FLOWCTRL_NONE,
    };

    tkl_uart_init(TUYA_UART_NUM_0, &base_cfg);

    uart_init_flag = 1;
}
#endif


#if 0
#include "bat_asr/bat_asr_api.h"

#define SUBFRAME_SZ_MS          (10)
#define SUBFRAME_SZ_BYTE	    (320)
#define FRAME_SZ_MS             (SUBFRAME_SZ_MS*6)
#define FRAME_SZ_BYTE           (SUBFRAME_SZ_BYTE*6)

//----Coming PCM stream needs 60ms per frame, 60ms-frame data needs dividing into 6 10ms-subframes
// uint16_t g_s16PcmData[FRAME_SZ_BYTE/2];

int bat_asr_main(void)
{
	int ret = 0;

    tkl_system_sleep(200);

	BAT_INST pBatAsr = NULL;
	ret = BatCreateInst(&pBatAsr);
	if (ret != 0) {
		bk_printf("Error: BatCreateInst fail with error code = %d\n", ret);
		return ret;
	}
	ret = BatStartProcess(pBatAsr);//start scheduling 
	if (ret != 0) {
		bk_printf("Error: asr start fail with error code = %d\n", ret);
		return ret;
	}  	
	
	int keyword_flag = 0;//keyword triggered flag:0, no trigger, 1: triggered.

    asr_msg_data_t msg_data;
    int mic_data_len = 0;
    uint8_t *mic_data = (uint8_t *)tkl_system_psram_malloc(FRAME_SZ_BYTE * 10);
    if (!mic_data) {
        bk_printf("%s, %d, malloc mic_data fail\n", __func__, __LINE__);
        goto bat_asr_exit;
    }
    bk_printf("Bat_ASR_Recog init \n");

	while(1) //need put this loop into keyword spotting thread
	{
	    //---This is where getting pcm from sound card: it is only for demo, using local function instead
	    // ret = snd_pcm_read(AUDIO_CARD_ID, g_s16PcmData, FRAME_SZ_BYTE);//AUDIO_CARD_ID is the right sound card number used, change it accordingly
        tkl_queue_fetch(asr_msg_queue, &msg_data, TKL_QUEUE_WAIT_FROEVER);
        // bk_printf("tkl_queue_fetch msg_data.len = %d, msg_data.data %p !\n", msg_data.len, msg_data.data);
        if (mic_data_len + msg_data.len > FRAME_SZ_BYTE * 10) {
            bk_printf("mic recv too large %d\n", mic_data_len + msg_data.len);
            msg_data.len = FRAME_SZ_BYTE * 10 - mic_data_len;
        }
        memcpy(mic_data + mic_data_len, msg_data.data, msg_data.len);
        mic_data_len += msg_data.len;
        if (msg_data.data) {
            // bk_printf("tkl_system_psram_free -> %p \n", msg_data.data);
            tkl_system_psram_free(msg_data.data);
        }
        if (mic_data_len < SUBFRAME_SZ_BYTE) {
            continue;
        }
	    // ret = snd_pcm_read(AUDIO_CARD_ID, g_s16PcmData, FRAME_SZ_BYTE);//AUDIO_CARD_ID is the right sound card number used, change it accordingly
        int i;
        int frame_count = 0;
        PAsrResult pResult = NULL;

        frame_count = mic_data_len / SUBFRAME_SZ_BYTE;

        // bk_printf("asr frame_count -> %d \n", frame_count);
        for (i = 0; i < frame_count; i++) { //here must be 6 interations
            ret = BatWriteAudio(pBatAsr, ((char *)mic_data) + i * SUBFRAME_SZ_BYTE, SUBFRAME_SZ_BYTE, false, &pResult);//start keyword deduction in loop
            if (ret != 0) {
                bk_printf("Error: WriteAudio fail with error code = %d\n", ret);
            }
            if (pResult != NULL) {
                bk_printf("Bat_ASR_Recog -> 智能管家\n");
                keyword_flag = 1;
                tuya_asr_event(1);
            }
            mic_data_len -= SUBFRAME_SZ_BYTE;
        }
        // bk_printf("asr mic_data_len -> %d \n", mic_data_len);
        if (mic_data_len) {
            memmove(mic_data, mic_data + (frame_count * SUBFRAME_SZ_BYTE),  mic_data_len);
        }
    }

bat_asr_exit:
	ret = BatStopProcess(pBatAsr);
	if (ret != 0) {
		bk_printf("Error: asr stop fail with error code = %d\n", ret);
		return ret;
	}		
	ret = BatDestroyInst(pBatAsr);//need calling it after keyword spotting thread is over, here put for demo only
	if (ret != 0) {
		bk_printf("Error: BatDestroyInst fail with error code = %d\n", ret);
		return ret;
	}

	pBatAsr = NULL;	
}
#endif

#include "tutuClear.h"
#include <os/mem.h>

#define __EN_EXTERNALLY_ALLOCATION__ // enable this define for externally malloc TUTU objects
#define __EN_DIAGNOSTICS__ //enable this to have the proper internal returned diagnostical information

#define SUBFRAME_SZ_BYTE	    (320)
#define FRAME_SZ_BYTE           (SUBFRAME_SZ_BYTE *2)
#define MAX_MIC_SIZE            FRAME_SZ_BYTE * 10 * 5


int TUTUClear_asr_main(void)
{
	int ret = 0;

    tkl_system_sleep(200);

    void           *pTUTUClearObject = NULL;
    void           *pExternallyAllocatedMem = NULL;
    uint8_t        *mic_data = NULL;
    int             mic_data_len = 0;

	/* =======================================================================
      1. memory allocation
	======================================================================== */
#ifdef __EN_EXTERNALLY_ALLOCATION__
	int i = TUTUClear_QueryMemSz();
    pExternallyAllocatedMem = os_malloc(i);
	bk_printf("tutuClear DM usage = %d bytes, addr = %p\n", i, pExternallyAllocatedMem);
#endif // __EN_EXTERNALLY_ALLOCATION__

	/* =======================================================================
	  2. wakeup state initialization
	======================================================================== */
    mic_data = (void *)tkl_system_psram_malloc(MAX_MIC_SIZE);
    if (NULL == mic_data) {
        goto __err_exit;
    }
    W16  TUTUClear_ret = TUTUClear_Init(pExternallyAllocatedMem,
						&pTUTUClearObject);
    if (TUTUClear_ret != TUTU_OK) {
        bk_printf("Fail to do TUTUClear_Init %d.\n", TUTUClear_ret);
        goto __err_exit;
    }
    W32 w32WakeWord;
    asr_msg_data_t msg_data;

#if TUYA_ENABLE_ASR_UART_DUMP    
    uart_init(460800);
#endif

    UINT_T timeout = TKL_QUEUE_WAIT_FROEVER;

    while (1)
    {
        // Prepare input buffers
        // tkl_queue_fetch(asr_msg_queue, &msg_data, TKL_QUEUE_WAIT_FROEVER);
        int rt = tkl_queue_fetch(asr_msg_queue, &msg_data, timeout);
    
        // if (rt != OPRT_OK) {
        //     // bk_printf("asr  TUTUClear_Init \n");
        //     TUTUClear_Init(pExternallyAllocatedMem, &pTUTUClearObject);
        //     mic_data_len = 0;
        //     timeout = TKL_QUEUE_WAIT_FROEVER;
        //     continue;
        // }
        // timeout = 500;

        if (mic_data_len + msg_data.len > (MAX_MIC_SIZE)) {
            bk_printf("mic recv too large %d\n", mic_data_len + msg_data.len);
            msg_data.len = MAX_MIC_SIZE - mic_data_len;
        }
        memcpy(mic_data + mic_data_len, msg_data.data, msg_data.len);
        mic_data_len += msg_data.len;
        if (msg_data.data) {
            tkl_system_psram_free(msg_data.data);
        }

        if (mic_data_len < FRAME_SZ_BYTE) {
            continue;
        }
        int frame_count = 0;
        frame_count = mic_data_len / FRAME_SZ_BYTE;
        // bk_printf("asr frame_count -> %d \n", frame_count);
        //! copy 320 * 2 byte
        for (i = 0; i < frame_count; i++) {

            TUTUClear_OneFrame(pTUTUClearObject, //accepting 20ms pcm stream
                (W16*)(mic_data + i * FRAME_SZ_BYTE),
                &w32WakeWord);

#if TUYA_ENABLE_ASR_UART_DUMP    
         tkl_uart_write(TUYA_UART_NUM_0, (mic_data + i * FRAME_SZ_BYTE), FRAME_SZ_BYTE);
#endif
            mic_data_len -= FRAME_SZ_BYTE;

           if (w32WakeWord != 0) {     //check wakeup 
                if (1 == w32WakeWord) {
                    bk_printf("TUTUClear_WakeWord -> heytuya\n"); 
                } else if (2 == w32WakeWord) {
                    bk_printf("TUTUClear_WakeWord -> 你好涂鸦\n");
                } else if (3 == w32WakeWord) {
                    bk_printf("TUTUClear_WakeWord -> 小智同学\n");
                } else {
                    bk_printf("TUTUClear_WakeWord-> unknow\n");
                }
                tuya_asr_event(1);

                // mic_data_len = 0;
                // timeout = TKL_QUEUE_WAIT_FROEVER;
                // TUTUClear_Init(pExternallyAllocatedMem, &pTUTUClearObject);
                // break;
            }
        }

        // bk_printf("asr mic_data_len -> %d \n", mic_data_len);
        if (mic_data_len) {
            memmove(mic_data, mic_data + (frame_count * FRAME_SZ_BYTE),  mic_data_len);
        }
    }

__err_exit:
	/* ========================================================================
	 delete Objects and release workspace 
    ==========================================================================*/
	TUTUClear_Release(&pTUTUClearObject);

	// release buffer
    if (pExternallyAllocatedMem != NULL ) os_free(pExternallyAllocatedMem);
    if (mic_data != NULL) tkl_system_psram_free(mic_data);
}

void rtos_dump_task_list(void);
void rtos_dump_task_runtime_stats(void);

STATIC TKL_THREAD_HANDLE sg_debug   = NULL;

static void debug_task_main(void *param_data)
{
    for (;;) {

            rtos_dump_task_list();
            rtos_dump_task_runtime_stats();
            tkl_system_sleep(1000);
    }
}

STATIC TKL_THREAD_HANDLE sg_hrd_hdl = NULL;

VOID_T tuya_asr_init(VOID_T)
{
    tkl_asr_init(asr_cpu1_event, NULL);
    tkl_queue_create_init(&asr_msg_queue, sizeof(asr_msg_data_t), 500);
    tkl_thread_create_in_psram(&sg_hrd_hdl, "tuya_asr", 1024*4, 4, TUTUClear_asr_main, NULL);
    // tkl_thread_create_in_psram(&sg_debug, "tuya_debug", 1024*4, 5, debug_task_main, NULL);
}
