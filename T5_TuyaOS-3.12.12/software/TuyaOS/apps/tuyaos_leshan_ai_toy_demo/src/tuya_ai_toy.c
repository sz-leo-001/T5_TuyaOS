#include "tuya_ai_toy.h"
#include "tuya_device_cfg.h"
#include "tal_log.h"
#include "tal_memory.h"
#include "tal_thread.h"
#include "tkl_audio.h"
#include "tuya_ringbuf.h"
#include "tuya_devos_utils.h"
#include "tal_semaphore.h"
#include "tal_queue.h"
#include "tal_system.h"
#include "tal_network.h"
#include "tal_mutex.h"
#include "tkl_thread.h"
#include "tal_sw_timer.h"
#include "base_event.h"
#include "tuya_iot_com_api.h"
#include "tuya_iot_wifi_api.h"
#include "tuya_speaker_service.h"
#include "media_src_zh.h"
#include "media_src_en.h"
#include "tuya_led.h"
#include "tuya_key.h"
#include "tuya_ai_biz.h"
#include "tuya_ai_display.h"
#include "audio_recorder.h"
#include "tuya_ai_proc.h"
#include "tkl_video_enc.h"
#include "tkl_semaphore.h"

#define AI_TOY_PARA                     "ai_toy_para"
#define LONG_KEY_TIME                   3000
#define TOY_SLEEP_TIMEOUT               (30 * 1000)
#define AI_CORPUS_TIMEOUT               1500
#define AI_CORPUS_TOTAL_NUM             3
//!  video
#define MAX_INPUT_RINGBUG_SIZE          (128*1024)
#define MAX_INPUT_BUF_SIZE              (16*1024)

#define AI_TOY_ALERT_PLAY_ID        "ai_toy_alert"

typedef struct {
    OPERATE_RET (*network_status_get)(TY_AI_NET_STATUS_E *status);
    OPERATE_RET (*upload_start)(VOID);
    OPERATE_RET (*upload_data)(CHAR_T *buf, UINT_T len);
    OPERATE_RET (*upload_stop)(VOID);
} TY_AI_OPS_T;

typedef enum {
    AI_TOY_PLAYER_IDLE,
    AI_TOY_PLAYER_REDAY,
    AI_TOY_PLAYER_START,
    AI_TOY_PLAYER_STOP,
} ai_toy_player_state_t;

typedef enum {
    AI_TOY_IDLE,
    AI_TOY_LISTEN,
    AI_TOY_UPLOAD,
    AI_TOY_THINK,
    AI_TOY_SPEAK,
} ai_toy_state_t;

typedef struct {
    TY_AI_OPS_T                  ops;
    INT_T                        player_stat;
    BOOL_T                       vad_active;
    ai_toy_state_t               state;
    UINT8_T                      volume;             // 音量, 0~100
    UINT8_T                      player_resume_flag: 1;  // 播放器需要恢复
    UINT8_T                      player_reply_flag: 1;   // 播放器需要重播
    UINT8_T                      player_next_flag: 1;    // 播放器需要重新请求播放
    GW_WIFI_NW_STAT_E            nw_stat;            // 网络状态
    ty_ai_proc_t                 *llm;
    TIMER_ID                     sleep_timer;
} TY_AI_TOY_T;


STATIC TY_AI_TOY_T         *s_ai_toy = NULL;
STATIC LED_HANDLE           s_ai_toy_led;
STATIC UINT8_T              s_lang =  TY_AI_DEFAULT_LANG;

STATIC TIMER_ID sw_corpus_timer_id = NULL;
STATIC TKL_SEM_HANDLE app_corpus_insert_sem = NULL;
THREAD_HANDLE corpus_task_handle = NULL;

OPERATE_RET ty_ai_toy_alert(TY_AI_TOY_ALERT_TYPE type, BOOL_T send_eof);
STATIC OPERATE_RET _report_sysinfo(VOID);

void ai_toy_led_on(void)
{
    tuya_set_led_light_type(s_ai_toy_led, OL_HIGH, 200, 0xFFFF);
}

void ai_toy_led_off(void)
{
    tuya_set_led_light_type(s_ai_toy_led, OL_LOW, 200, 0xFFFF);
}

void ai_toy_led_flash(int time)
{
    tuya_set_led_light_type(s_ai_toy_led, OL_FLASH_LOW, time, 0xFFFF);
}


int ai_toy_state_update(TY_AI_TOY_T *toy, uint8_t state)
{
    char *toy_state_str[] = {
        "AI_TOY_IDLE",
        "AI_TOY_LISTEN",
        "AI_TOY_UPLOAD",
        "AI_TOY_THINK",
        "AI_TOY_SPEAK"
    };

    TAL_PR_DEBUG("ai_toy stat change: %s -> %s", toy_state_str[toy->state], toy_state_str[state]);
    toy->state = state;
    //! lcd update
    tuya_ai_display_msg(&state, 1, TY_DISPLAY_TP_CHAT_STAT);

    if (AI_TOY_LISTEN == toy->state) {
        tal_sw_timer_start(toy->sleep_timer, TOY_SLEEP_TIMEOUT, TAL_TIMER_ONCE);
    }

    toy->vad_active = false;

    return OPRT_OK;
}

void ai_toy_player_stop(TY_AI_TOY_T *toy)
{
    if (tuya_speaker_service_tone_is_playing()) {
        tuya_speaker_service_tone_stop();
    }
    if (tuya_audio_player_get_status(TUYA_AUDIO_PLAYER_TYPE_MUSIC) == TUYA_PLAYER_STATE_PLAYING) {
        TAL_PR_DEBUG("music is playing, pause");
        tuya_speaker_service_pause(0);
    }
    toy->player_stat = AI_TOY_PLAYER_STOP;
}


OPERATE_RET _event_play_status_cb(TUYA_PLAYER_EVENT_INFO_S *event, VOID *user_data)
{
    if (!event)
        return OPRT_OK;
    
    TY_AI_TOY_T *toy = (TY_AI_TOY_T *)user_data;
    static CHAR_T *last_play_url = NULL;
    TAL_PR_DEBUG("player event: %d, url: %s, last_url: %s", event->event, event->url, last_play_url);
    if (event->event == TUYA_PLAYER_EVENT_FINISHED ||
        event->event == TUYA_PLAYER_EVENT_STOPPED) {
        if (strstr(event->url, AI_TOY_ALERT_PLAY_ID) != NULL) {
            TAL_PR_DEBUG("alert player stop event");
            return 0;
        }
        // 忽略重复的stop事件
        if (last_play_url && strcmp(event->url, last_play_url) == 0) {
            TAL_PR_DEBUG("ignore repeat stop event");
            return 0;
        } else {
            if (last_play_url) {
                tal_free(last_play_url);
            }
            last_play_url = strdup(event->url);
        }
        // 监测player stop状态，重新触发下一轮对话录音
        TAL_PR_DEBUG("toy->state %d", toy->state);
        if (AI_TOY_SPEAK == toy->state) {
            audio_recorder_mode_t mode = audio_recorder_mode_get();
            toy->player_stat = AI_TOY_PLAYER_STOP;
            //ai_toy_state_update(toy, (AUDIO_RECODER_MODE_KEY_HOLD == mode || AUDIO_RECODER_MODE_WAKEUP == mode) ? AI_TOY_IDLE : AI_TOY_LISTEN);
            ai_toy_state_update(toy, (AUDIO_RECODER_MODE_KEY_HOLD == mode) ? AI_TOY_IDLE : AI_TOY_LISTEN);
		}
        if (toy->player_reply_flag) {
            // 触发重复播放
            TAL_PR_DEBUG("player reply event");
            toy->player_reply_flag = 0;
            OPERATE_RET ret = tuya_speaker_service_replay();
            TAL_PR_DEBUG("player reply ret: %d", ret);
            return ret;
        } else if (toy->player_next_flag) {
            // 触发重新请求播放
            TAL_PR_DEBUG("player next event");
            OPERATE_RET ret = tuya_speaker_service_next();
            TAL_PR_DEBUG("player next ret: %d", ret);
        } else if (strstr(event->url, "bin://") != NULL &&
                   tuya_audio_player_get_status(TUYA_AUDIO_PLAYER_TYPE_MUSIC) == TUYA_PLAYER_STATE_PAUSED &&
                   toy->player_resume_flag) {
            TAL_PR_DEBUG("music resume");
            if (tuya_speaker_service_resume(0) == OPRT_OK) {
                return OPRT_OK;
            }
        }
        TAL_PR_DEBUG("player stop event");
    }  else if (event->event == TUYA_PLAYER_EVENT_PAUSED) {
        TAL_PR_DEBUG("player pause event");
    } else if (event->event == TUYA_PLAYER_EVENT_STARTED) {
        TAL_PR_DEBUG("player start event %d", toy->player_stat);
        if (AI_TOY_THINK == toy->state || AI_TOY_UPLOAD == toy->state) {
            toy->player_stat = AI_TOY_PLAYER_START;
            ai_toy_state_update(toy, AI_TOY_SPEAK);
        }
    } else {
        return 0;
    }
}

STATIC OPERATE_RET _network_status_get(TY_AI_NET_STATUS_E *status)
{
    if (status) {
        TY_AI_TOY_T *ctx = s_ai_toy;

        if (ctx->nw_stat == STAT_UNPROVISION_AP_STA_UNCFG) {
            *status = TY_AI_NET_STATUS_UNCFG;
        } else if (ctx->nw_stat != STAT_CLOUD_CONN || !ty_ai_chat_is_online()) {
            *status = TY_AI_NET_STATUS_DISCONNECTED;
        } else {
            *status = TY_AI_NET_STATUS_CONNECTED;
        }
    }
    return OPRT_OK;
}


STATIC VOID ai_toy_key_process(UINT_T port, PUSH_KEY_TYPE_E type, INT_T cnt) 
{
    static char *keystr[] = {
        "NORMAL_KEY",
        "SEQ_KEY",
        "LONG_KEY",
        "RELEASE_KEY",
        "DOUBLE_CLICK_KEY",
        "TRIPLE_CLICK_KEY",
    };

    TAL_PR_DEBUG("[%s %d]--------------key process type: %s, %d", __func__, __LINE__, keystr[type], cnt);


#if defined(T5AI_BOARD_EVB) && T5AI_BOARD_EVB == 1
    if (port == TUYA_GPIO_NUM_12) {

        #define TOY_VOLUME_SETUP    20

        switch (type) {

        case NORMAL_KEY: {  //! 音量 +
            if (s_ai_toy && s_ai_toy->volume < 100) {
                if (s_ai_toy->volume % TOY_VOLUME_SETUP) {
                    s_ai_toy->volume = (s_ai_toy->volume / TOY_VOLUME_SETUP + 1) * TOY_VOLUME_SETUP;
                } else {
                    s_ai_toy->volume += TOY_VOLUME_SETUP;
                }
                TAL_PR_DEBUG("volume %d", s_ai_toy->volume);
                tkl_ao_set_vol(TKL_AUDIO_TYPE_BOARD, TKL_AO_0, NULL, s_ai_toy->volume);
                tuya_ai_display_msg(&s_ai_toy->volume, 1, TY_DISPLAY_TP_VOLUME);
                _report_sysinfo();
                CHAR_T buf[32] = {0};
                snprintf(buf, sizeof(buf), "{\"volume\": %d}", s_ai_toy->volume);
                wd_common_write(AI_TOY_PARA, (CONST BYTE_T *)buf, strlen(buf));
            }
        } break;

        case LONG_KEY: {
            TAL_PR_DEBUG("Reset ctrl data!");
            tuya_iot_wf_gw_fast_unactive(GWCM_OLD, WF_START_SMART_AP_CONCURRENT);
        } break;

        case SEQ_KEY: {     //! 音量 -
            if (s_ai_toy && s_ai_toy->volume > 0) {
                if (s_ai_toy->volume % TOY_VOLUME_SETUP) {
                    s_ai_toy->volume = (s_ai_toy->volume / TOY_VOLUME_SETUP) * TOY_VOLUME_SETUP;
                } else {
                    s_ai_toy->volume -= TOY_VOLUME_SETUP;
                }
                TAL_PR_DEBUG("volume %d", s_ai_toy->volume);
                tkl_ao_set_vol(TKL_AUDIO_TYPE_BOARD, TKL_AO_0, NULL, s_ai_toy->volume);
                tuya_ai_display_msg(&s_ai_toy->volume, 1, TY_DISPLAY_TP_VOLUME);
                _report_sysinfo();
                CHAR_T buf[32] = {0};
                snprintf(buf, sizeof(buf), "{\"volume\": %d}", s_ai_toy->volume);
                wd_common_write(AI_TOY_PARA, (CONST BYTE_T *)buf, strlen(buf));
            }
        }

        }

        return;
    }
#endif

    GW_WIFI_NW_STAT_E cur_nw_stat = 0;
    get_wf_gw_nw_status(&cur_nw_stat);
    if (cur_nw_stat == STAT_UNPROVISION_AP_STA_UNCFG) {
        ty_ai_toy_alert(TOY_ALERT_TYPE_NETWORK_CFG, TRUE);
        tuya_ai_display_msg(NULL, 0, TY_DISPLAY_TP_STAT_NETCFG);
        return;
    }

    switch (type) {
        
    case NORMAL_KEY: {
        //! 按键唤醒
        audio_recorder_start();
    } break;

    case TRIPLE_CLICK_KEY: {
        audio_recorder_mode_t mode = audio_recorder_mode_get();
        mode = (mode + 1) % AUDIO_RECODER_MODE_MAX;
		if (mode == AUDIO_RECODER_MODE_KEY_HOLD)
		{
		    mode = AUDIO_RECODER_MODE_KEY_ONCE;
		}
        audio_recorder_mode_set(mode);	
        TAL_PR_DEBUG("audio_recorder mode %d", mode);
        CHAR_T buf[32] = {0};
        snprintf(buf, sizeof(buf), "{\"wakeup\": %d}", mode);
        int ret = wd_user_param_write((CONST BYTE_T *)buf, strlen(buf));
        TAL_PR_DEBUG("wakeup mode param write = %d",ret);		
    } break;

    case LONG_KEY: {
        //! 注释后，支持长按说话录音打断当前会话
        // if (AI_TOY_IDLE == s_ai_toy->state) {
        audio_recorder_key_vad_set(1);
        ai_toy_state_update(s_ai_toy, AI_TOY_LISTEN);
        // }
    } break;
     
    case RELEASE_KEY: {
        // if (AI_TOY_LISTEN == s_ai_toy->state) {
           audio_recorder_key_vad_set(0);
        // }
    } break;

    case DOUBLE_CLICK_KEY:
        //tuya_iot_wf_gw_unactive();
        tuya_iot_wf_gw_reset();
        break;

    }
}


void ai_toy_audio_recoder_cb(audio_recorder_msg_t *msg, void *user_data)
{
    int rt = 0;
    TY_AI_TOY_T *ai_toy = (TY_AI_TOY_T *)user_data;

    switch (msg->state) {

    case AUDIO_RECODER_MODE_UPDATE:
        ai_toy_led_off();
        //! 播放停止
        ai_toy_player_stop(ai_toy);
        //! lcd 显示更新
        tuya_ai_display_msg(&msg->mode, 1, TY_DISPLAY_TP_CHAT_MODE);
        //! llm 中止处理
        ty_ai_proc_event_send(ai_toy->llm, AI_PROC_INTERRUPT_EVENT, NULL, 0);
        //! player 播放提示音
        ty_ai_toy_alert(TOY_ALART_TYPE_LONG_KEY_TALK + msg->mode, TRUE);
        //! 根据模式设置状态
        ai_toy_state_update(ai_toy, AI_TOY_IDLE);
        TAL_PR_DEBUG("AUDIO_RECODER_MODE_UPDATE");
        break;

    case AUDIO_RECODER_WAKEUP:  //! 唤醒打断
        TAL_PR_DEBUG("AUDIO_RECODER_WAKEUP");
    case AUDIO_RECODER_START:   //! 按键打断
        TAL_PR_DEBUG("AUDIO_RECODER_START");
        //! 显示状态更新
        ai_toy_led_on();
        //! 播放停止
        ai_toy_player_stop(ai_toy);
        //! llm 中止处理
        ty_ai_proc_event_send(ai_toy->llm, AI_PROC_INTERRUPT_EVENT, NULL, 0);
        //! 播放提示音
        ty_ai_toy_alert(TOY_ALART_TYPE_WAKEUP, TRUE);
        //! 设备状态更新
        ai_toy_state_update(ai_toy, (AUDIO_RECODER_MODE_KEY_HOLD == msg->mode) ? AI_TOY_IDLE : AI_TOY_LISTEN);
        break;

    case AUDIO_RECODER_STOP:
        //! 显示状态更新
        TAL_PR_DEBUG("AUDIO_RECODER_STOP");
        ai_toy_led_off();
        //! 播放停止
        ai_toy_player_stop(ai_toy);
        ai_toy_state_update(ai_toy,  AI_TOY_IDLE);
        break;

    case AUDIO_RECODER_VAD_START:
        if (AI_TOY_LISTEN != ai_toy->state && //! 支持自由说模式, 说话打断
           (AI_TOY_SPEAK  != ai_toy->state || AUDIO_RECODER_MODE_FREE != msg->mode)) {
            break;
        }
        //! TODO: 随意说状态更新
        TAL_PR_DEBUG("----------AUDIO_RECODER_VAD_START----------");
        ai_toy->vad_active = true;
        tal_sw_timer_stop(ai_toy->sleep_timer);
        //! 播放停止
        ai_toy_player_stop(ai_toy);
        //! led show
        ai_toy_led_flash(100);
        //! audio upload
        if (OPRT_OK != ty_ai_proc_event_send(ai_toy->llm, AI_PROC_AUDIO_EVENT, msg->data, msg->datalen)) {
            ai_toy_state_update(ai_toy,  AI_TOY_IDLE);
            ty_ai_toy_alert(TOY_ALERT_TYPE_NETWORK_DISCONNECT, TRUE);
            ai_toy_led_off();
        }
        break;

    case AUDIO_RECODER_VAD_SPEAK:
        if (AI_TOY_LISTEN != ai_toy->state && //! 支持自由说模式, 说话打断
           (AI_TOY_SPEAK  != ai_toy->state || AUDIO_RECODER_MODE_FREE != msg->mode)) {
            break;
        }
        if (OPRT_OK != ty_ai_proc_event_send(ai_toy->llm, AI_PROC_AUDIO_EVENT, msg->data, msg->datalen)) {
            ai_toy_state_update(ai_toy,  AI_TOY_IDLE);
            ty_ai_toy_alert(TOY_ALERT_TYPE_NETWORK_DISCONNECT, TRUE);
            ai_toy_led_off();
        }
        break;

    case AUDIO_RECODER_VAD_END:
        if (AI_TOY_LISTEN != ai_toy->state && //! 支持自由说模式, 说话打断
           (AI_TOY_SPEAK  != ai_toy->state || AUDIO_RECODER_MODE_FREE != msg->mode)) {
            break;
        }

        TAL_PR_DEBUG("----------AUDIO_RECODER_VAD_END----------");
        ai_toy_state_update(ai_toy, AI_TOY_UPLOAD);
        //! led end
        ai_toy_led_off();
        rt  = ty_ai_proc_event_send(ai_toy->llm, AI_PROC_AUDIO_EVENT, msg->data, msg->datalen);
        rt |= ty_ai_proc_event_send(ai_toy->llm, AI_PROC_FINSH_EVENT, NULL, 0);
        if (OPRT_OK != rt) {
            ai_toy_state_update(ai_toy,  AI_TOY_IDLE);
            ty_ai_toy_alert(TOY_ALERT_TYPE_NETWORK_DISCONNECT, TRUE);
        }
        
        TAL_PR_DEBUG("------leo----AUDIO_RECODER_FINSH----------");
        break;
    }
}

STATIC VOID_T __corpus_timer_cb(TIMER_ID timer_id, VOID_T *arg)
{
    tkl_semaphore_post(app_corpus_insert_sem);
}

STATIC VOID_T app_corpus_insert_task(VOID_T *args)
{
    static uint8_t cnt = 0;
    INT_T ret = 0;
    uint32_t wait_count = 0;
    
    while (1) {
        // 等待信号量，无限超时
        ret = tkl_semaphore_wait(app_corpus_insert_sem, 0xffffffff);
        if (ret != OPRT_OK) {
            tkl_system_sleep(1000); // 避免频繁重试
            continue;
        }
        
        // 确保计数器在有效范围内
        if (cnt >= AI_CORPUS_TOTAL_NUM) {
            cnt = 0;
        }
        
        // 处理语料插入逻辑
        ty_ai_toy_alert(TOY_ALART_TYPE_CORPUS_1 + cnt, TRUE);
        tkl_system_sleep(5);
        //bk_printf("-----------------leo  %d-----------------[%s %d]\r\n", tuya_speaker_service_tone_is_playing(), __func__, __LINE__);
        
        // 等待提示音播放完成，添加适当延时降低CPU使用率
        wait_count = 0;
        while(tuya_speaker_service_tone_is_playing()) {
            //bk_printf("-----------------leo wait %d-----------------[%s %d]\r\n", tuya_speaker_service_tone_is_playing(), __func__, __LINE__);
            tkl_system_sleep(1); // 增加延时时间
            wait_count++;
            // 防止无限等待（可选）
            if (wait_count > 1000 * 10) { // 10秒超时 
                bk_printf("[%s %d] Tone playing timeout\r\n", __func__, __LINE__);
                break;
            }
        }
        
        bk_printf("[%s %d] Corpus %d completed \r\n", __func__, __LINE__, cnt);
        
        // 更新计数器
        cnt = (cnt + 1) % AI_CORPUS_TOTAL_NUM;
    }
}


STATIC VOID ai_toy_text_display(int type, UCHAR_T *data, INT_T len)
{
    static char  ai_text[512];
    static int   ai_text_len = 0;

    if (AI_PROC_TEXT_START == type) {
        ai_text_len = 0;
    } if (AI_PROC_TEXT_DATA == type) {
        memcpy(ai_text + ai_text_len, data, len);
        ai_text_len += len;
        if (ai_text_len >= 80 * 3) {
            tuya_ai_display_msg(ai_text, ai_text_len, TY_DISPLAY_TP_AI_CHAT);
            ai_text_len = 0;
        }
    } else if (AI_PROC_TEXT_STOP == type) {
        tuya_ai_display_msg(ai_text, ai_text_len, TY_DISPLAY_TP_AI_CHAT);
        ai_text_len = 0;
    }
}


static int ai_toy_proc_output_cb(ai_proc_msg_t *msg,  void *user_data)
{
    // PR_DEBUG("ai_toy_proc call event %d", msg->event);

    TY_AI_TOY_T *toy = (TY_AI_TOY_T *)user_data;

    switch (msg->event) {

    case AI_PROC_UPLOAD_DONE:
        TAL_PR_DEBUG("AI_PROC_UPLOAD_DONE %d", toy->state);
        if (toy->state == AI_TOY_UPLOAD) {
            ai_toy_state_update(toy, AI_TOY_THINK);
        }
        break;

    case AI_PROC_ASR_OK:
        tal_sw_timer_start(sw_corpus_timer_id, AI_CORPUS_TIMEOUT, TAL_TIMER_ONCE);
        ai_toy_led_on();
        tuya_ai_display_msg(msg->data, msg->datalen, TY_DISPLAY_TP_HUMAN_CHAT);
        break;

    case AI_PROC_ASR_EMPTY:
        ai_toy_state_update(toy, (AUDIO_RECODER_MODE_KEY_HOLD == audio_recorder_mode_get()) ? AI_TOY_IDLE : AI_TOY_LISTEN);
        break;

    case AI_PROC_ASR_TIMEOUT:
        TAL_PR_DEBUG("AI_PROC_ASR_TIMEOUT %d", toy->state);
        break;

    case AI_PROC_UPLOAD_FAIL:
    case AI_PROC_TTS_ABORT: //！ TODO:
    case AI_PROC_TTS_TIMEOUT:
        ai_toy_state_update(toy, (AUDIO_RECODER_MODE_KEY_HOLD == audio_recorder_mode_get()) ? AI_TOY_IDLE : AI_TOY_LISTEN);
        ty_ai_toy_alert(TOY_ALERT_TYPE_NETWORK_DISCONNECT, TRUE);
        break;

    case AI_PROC_TTS_START:
        //! 播放&&TTS同步
        tal_sw_timer_stop(sw_corpus_timer_id);
        toy->player_stat = AI_TOY_PLAYER_REDAY;
        break;

    case AI_PROC_TTS_DATA:
        break;

    case AI_PROC_TTS_STOP:
        break;

    case AI_PROC_ASR_EMOJI:
        tuya_ai_display_msg(msg->data, msg->datalen, TY_DISPLAY_TP_EMOJI);
        break;

    case AI_PROC_TTS_EMOJI:
        break;

    //! 文本处理显示
    case AI_PROC_TEXT_START:
    case AI_PROC_TEXT_DATA:
    case AI_PROC_TEXT_STOP:
        ai_toy_text_display(msg->event, msg->data, msg->datalen);
        break;

    //! llm player control
    case AI_PROC_PLAY_CTL_PLAY:
        TAL_PR_DEBUG("AI_PROC_PLAY_CTL_PLAY");
        toy->player_resume_flag = 1;
        break;
    case AI_PROC_PLAY_CTL_PAUSE:
        TAL_PR_DEBUG("AI_PROC_PLAY_CTL_PAUSE");
        // 收到暂停或停止播放后，下次不再恢复播放音乐
        toy->player_resume_flag = 0;
        break;
    case AI_PROC_PLAY_CTL_REPLAY:
        TAL_PR_DEBUG("AI_PROC_PLAY_CTL_REPLAY");
        toy->player_reply_flag = 1;
        toy->player_resume_flag = 0;
        break;
    case AI_PROC_PLAY_CTL_RESUME:
        TAL_PR_DEBUG("AI_PROC_PLAY_CTL_RESUME");
        // 收到恢复播放后，下次恢复音乐
        toy->player_resume_flag = 1;
        break;
    case AI_PROC_CHAT_BREAK:
        TAL_PR_DEBUG("AI_PROC_CHAT_BREAK");
        //! 播放停止
        ai_toy_player_stop(toy);
        break;
    }
}

static INT_T ai_toy_h264_cb(TKL_VENC_FRAME_T *pframe)
{
    if (!s_ai_toy) {
        return 1;
    }

    if (!s_ai_toy->vad_active) {
        return 1;
    }

    if (pframe->pbuf == NULL || pframe->buf_size == 0) {
        return 0;
    }

    if (pframe->frametype != TKL_VIDEO_I_FRAME) {
        return 0;
    }
    //! video input
    int rt = ty_ai_proc_event_send(s_ai_toy->llm, AI_PROC_VIDEO_EVENT, pframe->pbuf, pframe->buf_size);

    TAL_PR_DEBUG("__h264_cb frame size %d, rt = %d", pframe->buf_size, rt);

    return 0;
}


STATIC INT_T _event_ota_process_cb(VOID_T *data)
{
    // stop audio
    TAL_PR_NOTICE("ota process, stop audio...");
    tkl_ai_stop(0, 0);
    return 0;
}

STATIC INT_T _event_ota_fail_cb(VOID_T *data)
{
    // FIXME: restart system
    TAL_PR_NOTICE("ota fail, restart system...");
    tal_system_reset();
    return 0;
}

STATIC INT_T _event_reset_cb(VOID_T *data)
{
    OPERATE_RET ret = OPRT_OK;

    ret = wd_common_delete(AI_TOY_PARA);
    TAL_PR_NOTICE("delete key=%s, ret = %d", AI_TOY_PARA, ret);
    return OPRT_OK;
}

STATIC VOID _wf_nw_stat_cb(GW_WIFI_NW_STAT_E nw_stat)
{
    // get language type: 0: chinese, 1: english
    CHAR_T *region = get_gw_region();
    if (0 == strlen(region)) {
        CHAR_T ccode[COUNTRY_CODE_LEN] = {0};
        tal_wifi_get_country_code(ccode);        
        s_lang = (NULL != strstr(ccode, "CN")? 0 : TY_AI_DEFAULT_LANG);
        tuya_ai_display_msg(&s_lang, 1, TY_DISPLAY_TP_LANGUAGE);
        TAL_PR_DEBUG("network status = %d, ccode %s, language %d", nw_stat, ccode, s_lang);
    } else {
        s_lang = (NULL != strstr(region, "AY")? 0 : TY_AI_DEFAULT_LANG);
        tuya_ai_display_msg(&s_lang, 1, TY_DISPLAY_TP_LANGUAGE);
        TAL_PR_DEBUG("network status = %d, region %s, language %d", nw_stat, region, s_lang);
    }
    TY_AI_TOY_T *ctx = s_ai_toy;
    if (ctx) {
        ctx->nw_stat = nw_stat;
    }

    uint8_t net_stat = 0;

    STATIC BOOL_T report_flag = FALSE;
    if (nw_stat == STAT_CLOUD_CONN && !report_flag) {
        _report_sysinfo();
    }

    switch (nw_stat) {

    case STAT_UNPROVISION_AP_STA_UNCFG:
        // 软重启，未配网，播报配网提示
        ty_ai_toy_alert(TOY_ALERT_TYPE_NETWORK_CFG, TRUE);
        tuya_ai_display_msg(NULL, 0, TY_DISPLAY_TP_STAT_NETCFG);
        tuya_ai_display_msg(&net_stat, 1, TY_DISPLAY_TP_STAT_NET);
        tuya_set_led_light_type(s_ai_toy_led, OL_FLASH_LOW, 200, 0xFFFF);
        break;

    case STAT_STA_DISC:
        tuya_ai_display_msg(&net_stat, 1, TY_DISPLAY_TP_STAT_NET);
        tuya_set_led_light_type(s_ai_toy_led, OL_LOW, 200, 0xFFFF);
        break;

    case STAT_CLOUD_CONN:
        net_stat = 1;
        tuya_ai_display_msg(&net_stat, 1, TY_DISPLAY_TP_STAT_NET);
        tuya_set_led_light_type(s_ai_toy_led, OL_HIGH, 200, 0xFFFF);
        break;
    }
}

STATIC INT_T _event_netcfg_err_cb(VOID_T *data)
{
    AP_CFG_ERR_CODE error_status = (AP_CFG_ERR_CODE *)data;
    if (error_status != AP_CFG_GW_ACTIVE_SUCCESS) {
        TAL_PR_NOTICE("netcfg fail");
        ty_ai_toy_alert(TOY_ALERT_TYPE_NETWORK_FAIL, TRUE);
    }
    return 0;
}

STATIC INT_T _event_session_new(VOID_T *data)
{
    TAL_PR_NOTICE("connected to server");
    ty_ai_toy_alert(TOY_ALERT_TYPE_NETWORK_CONNECTED, TRUE);
    tuya_ai_display_msg(NULL, 0, TY_DISPLAY_TP_STAT_ONLINE);
        tuya_ai_toy_battery_uninit();
        tuya_ai_toy_battery_init();

    return 0;
}

STATIC OPERATE_RET __ai_toy_config_load(TY_AI_TOY_T *ai_toy)
{
    OPERATE_RET rt = OPRT_OK;
    BYTE_T *value = NULL;
    UINT_T len = 0;

    // set default volume first
    ai_toy->volume = TY_SPK_DEFAULT_VOL;

    // read volume from kv
    TUYA_CALL_ERR_RETURN(wd_common_read(AI_TOY_PARA, &value, &len));
    // parse volume {"volume": 70}
    TAL_PR_DEBUG("read ai_toy config: %s", value);
    cJSON *root = ty_cJSON_Parse((CONST CHAR_T *)value);
    wd_common_free_data(value);
    if (root == NULL) {
        TAL_PR_ERR("parse ai_toy config fail");
        return -1;
    }
    cJSON *child = ty_cJSON_GetObjectItem(root, "volume");
    if (child == NULL) {
        TAL_PR_ERR("parse volume fail");
        // default volume
        // save volume to kv
        CHAR_T *value = ty_cJSON_Print(root);
        rt = wd_common_write(AI_TOY_PARA, (CONST BYTE_T *)value, strlen(value));
        ty_cJSON_FreeBuffer(value);
        if (rt != OPRT_OK) {
            TAL_PR_ERR("save volume to kv fail");
            ty_cJSON_Delete(root);
            return rt;
        }
    }
    if (child->valueint <= 100 && child->valueint >= 0) {
        ai_toy->volume = child->valueint;
    }
    ty_cJSON_Delete(root);
    return OPRT_OK;
}

STATIC OPERATE_RET __ai_toy_wakeup_config_load(TY_AI_TOY_T *s_ai_toy)
{
    OPERATE_RET rt = OPRT_OK;
    BYTE_T *value = NULL;
    UINT_T len = 0;
    cJSON *root = NULL;
	audio_recorder_mode_t mode = AUDIO_RECODER_MODE_KEY_ONCE;
    //---user defined region
    if (s_ai_toy)
    {
        //s_ai_toy->config.trigger_mode = TY_AI_TRIGGER_MODE_ONE_SHOT;
        TUYA_CALL_ERR_RETURN(wd_user_param_read (&value, &len));
        TAL_PR_DEBUG("read ai_toy wakeup config: %s", value);
        root = ty_cJSON_Parse((CONST CHAR_T *)value);
        wd_common_free_data(value);  
        if (root == NULL) {
            TAL_PR_ERR("parse ai_toy wakeup config fail");
            return -1;
        } 
        cJSON *child = ty_cJSON_GetObjectItem(root, "wakeup");
        if (child == NULL) {
            TAL_PR_ERR("parse wakeup config fail");
            // default wakeup mode
            // save wakeup mode to kv
            CHAR_T *value = ty_cJSON_Print(root);
            rt = wd_user_param_write((CONST BYTE_T *)value, strlen(value));
            ty_cJSON_FreeBuffer(value);
            if (rt != OPRT_OK) {
                TAL_PR_ERR("save wakeup mode to kv fail");
                ty_cJSON_Delete(root);
                return rt;
            }
        }
        if (child->valueint <= 3 && child->valueint >= 1) {
            //s_ai_toy->config.trigger_mode = child->valueint;
			mode = child->valueint;
			audio_recorder_mode_set(mode);
        }
        ty_cJSON_Delete(root);                    
    }
    return OPRT_OK;
}

STATIC OPERATE_RET _report_sysinfo(VOID)
{
    // report volume dp to cloud
    TAL_PR_DEBUG("report volume dp to cloud");
    CHAR_T *devid = tuya_iot_get_gw_id();
    TY_OBJ_DP_S dp = {
        .dpid = 3,
        .type = PROP_VALUE,
        .value.dp_value = s_ai_toy->volume,
    };
    return tuya_report_dp_async(devid, &dp, 1, NULL);
}

VOID ty_ai_toy_dp_cmd_cb(IN CONST TY_RECV_OBJ_DP_S *dp)
{
    for (UINT_T index = 0; index < dp->dps_cnt; index++) {
        // handle dp id = 3
        if (dp->dps[index].dpid == 3 && dp->dps[index].type == PROP_VALUE) {
            TAL_PR_DEBUG("SOC Rev DP Obj Cmd dpid:%d type:%d value:%d", dp->dps[index].dpid, dp->dps[index].type, dp->dps[index].value.dp_value);
            if (dp->dps[index].value.dp_value <= 100 && dp->dps[index].value.dp_value >= 0 && s_ai_toy->volume != dp->dps[index].value.dp_value) {
                // update cfg
                s_ai_toy->volume = dp->dps[index].value.dp_value;
                CHAR_T buf[32] = {0};
                snprintf(buf, sizeof(buf), "{\"volume\": %d}", s_ai_toy->volume);
                wd_common_write(AI_TOY_PARA, (CONST BYTE_T *)buf, strlen(buf));
                tkl_ao_set_vol(TKL_AUDIO_TYPE_BOARD, TKL_AO_0, NULL, s_ai_toy->volume);
                tuya_ai_display_msg(&s_ai_toy->volume, 1, TY_DISPLAY_TP_VOLUME);
                _report_sysinfo();
            }
        }
    }
}


OPERATE_RET ty_ai_toy_hardware_init(TY_AI_TOY_T *ai_toy, TY_AI_TOY_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;

    // init gpio
    TUYA_GPIO_BASE_CFG_T key_cfg = {
        .mode = TUYA_GPIO_PULLUP,
        .direct = TUYA_GPIO_INPUT,
        .level = TUYA_GPIO_LEVEL_HIGH
    };
    TUYA_CALL_ERR_LOG(tkl_gpio_init(cfg->audio_trigger_pin, &key_cfg));

    KEY_USER_DEF_S trigger_pin;
    trigger_pin.port                = cfg->audio_trigger_pin;
    trigger_pin.low_level_detect    = TRUE;
    trigger_pin.lp_tp               = LP_ONCE_TRIG;
    trigger_pin.long_key_time       = LONG_KEY_TIME;
    trigger_pin.seq_key_detect_time = 400;
    trigger_pin.call_back           = ai_toy_key_process;
    key_init(NULL, 0, 20);
    reg_proc_key(&trigger_pin);
    TUYA_CALL_ERR_LOG(tkl_gpio_irq_enable(cfg->audio_trigger_pin));

    //! led init
    tuya_create_led_handle(cfg->led_pin, OL_HIGH, &s_ai_toy_led);

#if defined(T5AI_BOARD_EVB) && T5AI_BOARD_EVB == 1
    KEY_USER_DEF_S net_pin;
    net_pin.port                    = TUYA_GPIO_NUM_12;
    net_pin.low_level_detect        = TRUE;
    net_pin.lp_tp                   = LP_ONCE_TRIG;
    net_pin.long_key_time           = LONG_KEY_TIME * 10;
    net_pin.seq_key_detect_time     = 200;
    net_pin.call_back               = ai_toy_key_process;
    reg_proc_key(&net_pin);
    TUYA_CALL_ERR_LOG(tkl_gpio_init(net_pin.port, &key_cfg));
    TUYA_CALL_ERR_LOG(tkl_gpio_irq_enable(net_pin.port));
#endif

    //! audio
    audio_recorder_cfg_t audio_cfg;
    AUDIO_RECORDER_CFG_INIT(&audio_cfg, ai_toy_audio_recoder_cb, ai_toy, cfg->spk_en_pin, TUYA_GPIO_LEVEL_LOW);
    audio_recorder_init(&audio_cfg);

    tkl_ao_set_vol(TKL_AUDIO_TYPE_BOARD, TKL_AO_0, NULL, ai_toy->volume);

    TAL_PR_NOTICE("ai toy hardware init sucess");

    return OPRT_OK;
}

VOID_T tuya_ai_camera_init(VOID_T)
{
    TKL_VENC_CONFIG_T h264_config;
    TAL_PR_NOTICE("[%s-leo]--------------------",__func__);
    // DVP:0, UVC:1
    h264_config.enable_h264_pipeline = 1; // dvp
    h264_config.put_cb = ai_toy_h264_cb;
    tkl_venc_init(0, &h264_config, 0);

    // dvp
    uint8_t uvc_status = 0xff;
    TKL_VI_CONFIG_T vi_config;
    TKL_VI_EXT_CONFIG_T ext_conf;

    ext_conf.type = TKL_VI_EXT_CONF_CAMERA;
    ext_conf.camera.camera_type = TKL_VI_CAMERA_TYPE_UVC;
    ext_conf.camera.fmt = TKL_CODEC_VIDEO_MJPEG;
    ext_conf.camera.power_pin = TUYA_GPIO_NUM_28;
    ext_conf.camera.active_level = TUYA_GPIO_LEVEL_HIGH;

    vi_config.isp.width = 480;
    vi_config.isp.height = 320;
    vi_config.isp.fps = 15;
    vi_config.pdata = &ext_conf;
    tkl_vi_init(&vi_config, 0);
    bk_printf("----- uvc end\r\n");
}


STATIC VOID ai_toy_sleep_timer(TIMER_ID timer_id, VOID_T *arg)
{
    OPERATE_RET rt = OPRT_OK;
    TY_AI_TOY_T *ctx = (TY_AI_TOY_T *)arg;
    TAL_PR_NOTICE("ai proc ai_toy_sleep_timer");

    //! 需要重新唤醒
    if (!tuya_speaker_service_is_playing()) {
        audio_recorder_stop();
    } else {
        tal_sw_timer_start(ctx->sleep_timer, TOY_SLEEP_TIMEOUT, TAL_TIMER_ONCE);
    }
}


OPERATE_RET ty_ai_toy_alert(TY_AI_TOY_ALERT_TYPE type, BOOL_T send_eof)
{
    OPERATE_RET ret = OPRT_OK;

    TAL_PR_DEBUG("toy alert type=%d", type);
    CONST CHAR_T *audio_data = NULL;
    UINT32_T audio_size = 0;

    switch (type) {
    case TOY_ALERT_TYPE_POWER_ON:
        audio_data = (s_lang == 0) ? media_src_prologue_zh : media_src_prologue_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_prologue_zh) : sizeof(media_src_prologue_en);     
        break;

    case TOY_ALERT_TYPE_NOT_ACTIVE:
        audio_data = (s_lang == 0) ? media_src_network_conn_zh : media_src_network_conn_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_network_conn_zh) : sizeof(media_src_network_conn_en);
        break;
        
    case TOY_ALERT_TYPE_NETWORK_CFG:
        audio_data = (s_lang == 0) ? media_src_network_config_zh : media_src_network_config_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_network_config_zh) : sizeof(media_src_network_config_en);   
        break;

    case TOY_ALERT_TYPE_NETWORK_CONNECTED:
        audio_data = (s_lang == 0) ? media_src_network_conn_success_zh : media_src_network_conn_success_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_network_conn_success_zh) : sizeof(media_src_network_conn_success_en);   
        break;

    case TOY_ALERT_TYPE_NETWORK_FAIL:
        audio_data = (s_lang == 0) ? media_src_network_conn_failed_zh : media_src_network_conn_failed_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_network_conn_failed_zh) : sizeof(media_src_network_conn_failed_en);  
        break;

    case TOY_ALERT_TYPE_NETWORK_DISCONNECT:
        audio_data = (s_lang == 0) ? media_src_network_reconfigure_zh : media_src_network_reconfigure_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_network_reconfigure_zh) : sizeof(media_src_network_reconfigure_en);
        break;
    case TOY_ALERT_TYPE_BATTERY_LOW:
        audio_data = (s_lang == 0) ? media_src_low_battery_zh : media_src_low_battery_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_low_battery_zh) : sizeof(media_src_low_battery_en);
        break;

    case TOY_ALERT_TYPE_PLEASE_AGAIN:
        audio_data = (s_lang == 0) ? media_src_please_again_zh : media_src_please_again_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_please_again_zh) : sizeof(media_src_please_again_en);
        break;
        
    case TOY_ALART_TYPE_WAKEUP:
        audio_data = (s_lang == 0) ? media_src_ai_zh : media_src_ai_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_ai_zh) : sizeof(media_src_ai_en);
        break;

    case TOY_ALART_TYPE_LONG_KEY_TALK:
        audio_data = (s_lang == 0) ? media_src_long_press_zh : media_src_long_press_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_long_press_zh) : sizeof(media_src_long_press_en);    
        break;

    case TOY_ALART_TYPE_KEY_TALK:
        audio_data = (s_lang == 0) ? media_src_press_talk_zh : media_src_press_talk_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_press_talk_zh) : sizeof(media_src_press_talk_en); 
        break;

    case TOY_ALART_TYPE_WAKEUP_TALK:
        audio_data = (s_lang == 0) ? media_src_wakeup_chat_zh : media_src_wakeup_chat_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_wakeup_chat_zh) : sizeof(media_src_wakeup_chat_en); 
        break;
        
    case TOY_ALART_TYPE_RANDOM_TALK:
        audio_data = (s_lang == 0) ? media_src_free_chat_zh : media_src_free_chat_en;
        audio_size = (s_lang == 0) ? sizeof(media_src_free_chat_zh) : sizeof(media_src_free_chat_en); 
        break;

    case TOY_ALART_TYPE_CORPUS_1:
        audio_data = media_src_bm_1_zh;
        audio_size = sizeof(media_src_bm_1_zh); 
        break;

    case TOY_ALART_TYPE_CORPUS_2:
        audio_data = media_src_bm_2_zh;
        audio_size = sizeof(media_src_bm_2_zh);
        break;

    case TOY_ALART_TYPE_CORPUS_3:
        audio_data = media_src_bm_3_zh;
        audio_size = sizeof(media_src_bm_3_zh);
        break;

    /*case TOY_ALART_TYPE_CORPUS_4:
        audio_data = media_src_bm_4_zh;
        audio_size = sizeof(media_src_bm_4_zh);
        break;

    case TOY_ALART_TYPE_CORPUS_5:
        audio_data = media_src_bm_5_zh;
        audio_size = sizeof(media_src_bm_5_zh);
        break;

    case TOY_ALART_TYPE_CORPUS_6:
        audio_data = media_src_bm_6_zh;
        audio_size = sizeof(media_src_bm_6_zh);
        break;

    case TOY_ALART_TYPE_CORPUS_7:
        audio_data = media_src_bm_7_zh;
        audio_size = sizeof(media_src_bm_7_zh);
        break;*/

    default:
        return OPRT_INVALID_PARM;
    }

    tuya_speaker_service_tone_play_data(AI_TOY_ALERT_PLAY_ID, TUYA_AI_CHAT_AUDIO_FORMAT_MP3, audio_data, audio_size);

    return ret;
}



OPERATE_RET ty_ai_toy_create(TY_AI_TOY_T **ai_toy)
{
    OPERATE_RET rt = OPRT_OK;
    TY_AI_TOY_T *toy;

    toy = tkl_system_psram_malloc(sizeof(TY_AI_TOY_T));
    if (toy == NULL) {
        TAL_PR_ERR("ai_toy malloc failed");
        goto __error;
    }
    memset(toy, 0, sizeof(TY_AI_TOY_T));
    TAL_PR_NOTICE("ty_ai_toy_create...");

    ty_ai_proc_cfg_t cfg = {
        .output_cb = ai_toy_proc_output_cb,
        .user_data = toy
    };
    
    toy->llm = ty_ai_proc_create(&cfg);
    if (toy->llm  == NULL) {
        TAL_PR_ERR("toy->llm  malloc failed");
        goto __error;
    }

    TUYA_CALL_ERR_GOTO(tal_sw_timer_create(ai_toy_sleep_timer, toy, &toy->sleep_timer), __error);

    __ai_toy_config_load(toy);

    *ai_toy = toy;

    TAL_PR_NOTICE("ty_ai_toy_create success");
    return OPRT_OK;

__error:
    if (toy) {
        if (toy->llm) {
            ty_ai_proc_destroy(toy->llm);
        }

        if (toy->sleep_timer) {
            tal_sw_timer_delete(toy->sleep_timer);
        }
        tkl_system_psram_free(toy);
    }

    return rt;
}


OPERATE_RET ty_ai_toy_destroy(VOID)
{
    OPERATE_RET rt = OPRT_OK;

    TAL_PR_NOTICE("ty_ai_toy_destroy...");

    // unsubscribe event
    ty_unsubscribe_event(EVENT_OTA_PROCESS_NOTIFY, "ai_toy", _event_ota_process_cb);
    ty_unsubscribe_event(EVENT_OTA_FAILED_NOTIFY,  "ai_toy", _event_ota_fail_cb);
    ty_unsubscribe_event(EVENT_NETCFG_ERROR, "ai_toy", _event_netcfg_err_cb);
    ty_unsubscribe_event(EVENT_AI_SESSION_NEW, "ai_toy", _event_session_new);

    // should stop audio first
    TAL_PR_DEBUG("tkl_ai_stop...");
    TUYA_CALL_ERR_LOG(tkl_ai_stop(TKL_AUDIO_TYPE_BOARD, 0));
    if (NULL == s_ai_toy) {
        TAL_PR_NOTICE("s_ai_toy is null...");
        return OPRT_INVALID_PARM;
    }

    TY_AI_TOY_T *ctx = s_ai_toy;

    //! TODO: thread realse

    tkl_system_psram_free(ctx);
    s_ai_toy = NULL;

    TUYA_CALL_ERR_LOG(tkl_ai_uninit());

    if (sw_corpus_timer_id) {
        tal_sw_timer_stop(sw_corpus_timer_id);
        tal_sw_timer_delete(sw_corpus_timer_id);
        sw_corpus_timer_id = NULL;
    }

    if (corpus_task_handle) {
        tal_thread_delete(corpus_task_handle);
    }
    if (app_corpus_insert_sem) {
        tkl_semaphore_release(app_corpus_insert_sem);
    }

    TAL_PR_NOTICE("ty_ai_toy_destroy success");

    return OPRT_OK;
}

UINT8_T tuya_ai_get_lang()
{
    return s_lang;
}


OPERATE_RET ty_ai_toy_start(TY_AI_TOY_T *ai_toy)
{
    OPERATE_RET rt = OPRT_OK;
    if (NULL == ai_toy) {
        return OPRT_RESOURCE_NOT_READY;
    }

    TY_AI_TOY_T *ctx = ai_toy;

    ctx->ops.network_status_get   = _network_status_get;

#if defined(TUYA_UPLOAD_DEBUG) && (TUYA_UPLOAD_DEBUG == 1)
    ctx->ops.upload_start = ty_debug_upload_start_cb;
    ctx->ops.upload_data = ty_debug_upload_data_cb;
    ctx->ops.upload_stop = ty_debug_upload_stop_cb;
    ty_debug_init();
#endif

    // subscribe ota event
    ty_subscribe_event(EVENT_RESET,              "ai_toy", _event_reset_cb, SUBSCRIBE_TYPE_EMERGENCY);
    ty_subscribe_event(EVENT_OTA_PROCESS_NOTIFY, "ai_toy", _event_ota_process_cb, SUBSCRIBE_TYPE_NORMAL);
    ty_subscribe_event(EVENT_OTA_FAILED_NOTIFY,  "ai_toy", _event_ota_fail_cb, SUBSCRIBE_TYPE_NORMAL);
    ty_subscribe_event(EVENT_NETCFG_ERROR,       "ai_toy", _event_netcfg_err_cb, SUBSCRIBE_TYPE_NORMAL);
    ty_subscribe_event(EVENT_AI_SESSION_NEW,     "ai_toy", _event_session_new, SUBSCRIBE_TYPE_NORMAL);

    TUYA_SPEAKER_SERVICE_CONFIG_S player_cfg = {0};
    TUYA_CALL_ERR_GOTO(tuya_speaker_service_init(&player_cfg), __error);
    TUYA_CALL_ERR_GOTO(tuya_audio_player_set_event_callback(_event_play_status_cb, ai_toy), __error);

    tuya_iot_reg_get_wf_nw_stat_cb(_wf_nw_stat_cb);

    // tuya_ai_display_msg(&ai_toy->volume, 1, TY_DISPLAY_TP_VOLUME);

    ty_ai_proc_start(ctx->llm);

    TUYA_CALL_ERR_GOTO(tal_sw_timer_create(__corpus_timer_cb, NULL, &sw_corpus_timer_id), __error);
    tal_sw_timer_stop(sw_corpus_timer_id);
    TUYA_CALL_ERR_GOTO(tkl_semaphore_create_init(&app_corpus_insert_sem, 0, 1), __error);

    THREAD_CFG_T thread_cfg = {
        .thrdname = "corpus_insert_task",
        .priority = THREAD_PRIO_0,
        .stackDepth = 2048
    };
    TUYA_CALL_ERR_LOG(tal_thread_create_and_start(&corpus_task_handle, NULL, NULL, app_corpus_insert_task, NULL, &thread_cfg));

    TAL_PR_NOTICE("ty_ai_toy_start success");

    return OPRT_OK;

__error:

    TAL_PR_ERR("ty_ai_toy_start failed");
    ty_ai_toy_destroy();
    return rt;
}


OPERATE_RET ty_ai_toy_init(TY_AI_TOY_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;

    if (NULL == cfg) {
        return OPRT_INVALID_PARM;
    }
    if (s_ai_toy) {
        return OPRT_OK;
    }

    TAL_PR_NOTICE("ai_toy_init");
    //! TODO:
    tal_wifi_lp_disable();
    TUYA_CALL_ERR_GOTO(ty_ai_toy_create(&s_ai_toy), __error);
    TUYA_CALL_ERR_GOTO(ty_ai_toy_hardware_init(s_ai_toy, cfg), __error);
    TAL_PR_NOTICE("ai_toy_init: wakeup mode restore");
    __ai_toy_wakeup_config_load(s_ai_toy);
    // start ai toy
    TUYA_CALL_ERR_LOG(ty_ai_toy_start(s_ai_toy));

    return OPRT_OK;

__error:
    ty_ai_toy_destroy();

    return rt;
}
