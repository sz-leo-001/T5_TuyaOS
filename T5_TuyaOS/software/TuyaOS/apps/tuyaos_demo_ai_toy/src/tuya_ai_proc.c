#include "tuya_cloud_types.h"
#include "tal_system.h"
#include "tal_network.h"
#include "tuya_ai_encoder_opus_ipc.h"
#include "tuya_ai_proc.h"
#include "tuya_speaker_service.h"
#include "tal_log.h"
#include "tuya_device_cfg.h"
#include <math.h>
#include <float.h>  // 为 FLT_MAX 提供定义

//!  video
#define MAX_INPUT_RINGBUG_SIZE          (64*1024)
#define MAX_INPUT_BUF_SIZE              (16*1024)
#define LLM_IDLE_TIMEOUT                (30 * 1000)
#define LLM_TTS_TIMEOUT                 (15 * 1000)
#define LLM_ASR_TIMEOUT                 (15 * 1000)

#if defined(BM_RMS_VOLUME) && (BM_RMS_VOLUME == 1)
#include <float.h>
#include <math.h>
// 添加字节序定义，根据实际硬件配置
#define AUDIO_LITTLE_ENDIAN 1  // 若硬件使用大端格式，修改为0

#define INT16_MAX_ABS 32768.0f
// 添加CLAMP宏定义，用于限制数值在指定范围内
#ifndef CLAMP
#define CLAMP(x, min, max) (((x) < (min)) ? (min) : ((x) > (max)) ? (max) : (x))
#endif
static int bm_tts_volume = 0;
static float y_prev = 0;
static MUTEX_HANDLE rms_mutex;  // 保护RMS计算相关变量的互斥锁
#define MAX_SAMPLES_PER_FRAME (MAX_INPUT_BUF_SIZE / 2)  // 单帧最大样本数（16位样本）
static int16_t samples_buf[MAX_SAMPLES_PER_FRAME];       // 静态缓冲区，替代动态分配
#endif

STATIC VOID ai_proc_asr_timeout(TIMER_ID timer_id, VOID_T *arg)
{
    ty_ai_proc_t *llm = (ty_ai_proc_t *)arg;

    ai_proc_msg_t msg = {
        .data = NULL,
        .datalen = 0,
        .event = AI_PROC_ASR_TIMEOUT
    };

    TAL_PR_NOTICE("ai_proc_asr_timeout");

    if (llm->output_cb) {  // 增加回调检查
        llm->output_cb(&msg, llm->user_data);
    } else {
        TAL_PR_WARN("output_cb is NULL for AI_PROC_ASR_TIMEOUT");
    }
}


STATIC VOID ai_proc_tts_timeout(TIMER_ID timer_id, VOID_T *arg)
{
    ty_ai_proc_t *llm = (ty_ai_proc_t *)arg;

    ai_proc_msg_t msg = {
        .data = NULL,
        .datalen = 0,
        .event = AI_PROC_TTS_TIMEOUT
    };

    TAL_PR_NOTICE("ai_proc_tts_timeout");

    if (llm->output_cb) {  // 增加回调检查
        llm->output_cb(&msg, llm->user_data);
    } else {
        TAL_PR_WARN("output_cb is NULL for AI_PROC_TTS_TIMEOUT");
    }
}
int ty_ai_proc_video_write(ty_ai_proc_t *llm, uint8_t *data, uint16_t datalen)
{
    int rt = 0;

    tal_mutex_lock(llm->video_mutex);
    if (tuya_ring_buff_used_size_get(llm->video_ringbuf)) {
        tuya_ring_buff_reset(llm->video_ringbuf);
    }
    rt = tuya_ring_buff_write(llm->video_ringbuf, data, datalen);
    tal_mutex_unlock(llm->video_mutex);

    return rt;
}


int ty_ai_proc_video_push(ty_ai_proc_t *llm)
{
    int rt   = 0;
    int size = 0;

    tal_mutex_lock(llm->video_mutex);
    size = tuya_ring_buff_read(llm->video_ringbuf, llm->video_buf, MAX_INPUT_BUF_SIZE * 2);
    if (size > 0) {
        ai_proc_msg_t msg = {
            .event   = AI_PROC_VIDEO_EVENT,
            .data    = NULL,
            .datalen = 0,
        };
        msg.data =  tkl_system_psram_malloc(size + 1);
        if (NULL == msg.data) {
            TAL_PR_NOTICE("tkl_system_psram_malloc failed");
            tal_mutex_unlock(llm->video_mutex);
            return OPRT_MALLOC_FAILED;
        }
        msg.datalen = size;
        memcpy(msg.data, llm->video_buf, size);
        msg.data[size] = 0;
        rt = tal_queue_post(llm->event, &msg, 0);
        TAL_PR_DEBUG("AI_PROC_VIDEO_EVENT");
    }
    tal_mutex_unlock(llm->video_mutex);

    return rt;
}



int ty_ai_proc_event_send(ty_ai_proc_t *llm, int event, uint8_t *data, uint16_t datalen)
{
    int rt = 0;
    ai_proc_msg_t msg = {0};

    if (!ty_ai_chat_is_online()) {
        TAL_PR_DEBUG("ai is not online");
        return OPRT_NETWORK_ERROR;
    }

    msg.event   = event;
    msg.data    = NULL;
    msg.datalen = 0;

    if (data && datalen) {
        if (AI_PROC_VIDEO_EVENT == event) {
        #if ENABLE_VIDEO_ONE_FRAME
            return ty_ai_proc_video_write(llm, data, datalen);
        #else
            tal_mutex_lock(llm->video_mutex);
            tuya_ring_buff_write(llm->video_ringbuf, data, datalen);
            tal_mutex_unlock(llm->video_mutex);
        #endif
        } else {
            msg.data =  tkl_system_psram_malloc(datalen + 1);
            if (NULL == msg.data) {
                TAL_PR_NOTICE("tkl_system_psram_malloc failed");
                return OPRT_MALLOC_FAILED;
            }
            msg.datalen = datalen;
            memcpy(msg.data, data, datalen);
            msg.data[datalen] = 0;
        }
    }

    rt = tal_queue_post(llm->event, &msg, 0);
    if (OPRT_OK != rt && msg.data && msg.datalen) {
        TAL_PR_DEBUG("ai llm send faied %d", rt);
        tkl_system_psram_free(msg.data);
    }

    #if ENABLE_VIDEO_ONE_FRAME
    if (AI_PROC_AUDIO_EVENT == event) {
        ty_ai_proc_video_push(llm);
    }
    #endif

    return rt;
}

STATIC OPERATE_RET ai_proc_skill_process(ty_ai_proc_t *llm, AI_CHAT_SKILL_T *skill)
{
    int rt = OPRT_OK;

    if (skill == NULL || skill->json == NULL) {
        TAL_PR_ERR("skill is NULL");
        return OPRT_INVALID_PARM;
    }

    // demo code for custom skill info dump
    CHAR_T *tmp = ty_cJSON_PrintUnformatted(skill->json);
    TAL_PR_DEBUG("skill type: %s, data: %s", skill->type, tmp);
    ty_cJSON_FreeBuffer(tmp);

    ty_cJSON *json = skill->json;
    if (strcmp(skill->type, "CloudEvent") == 0) {
        ty_cJSON *action = ty_cJSON_GetObjectItem(json, "action");
        if (action && strcmp(action->valuestring, "TriggerAiChat") == 0) {
            ty_cJSON *node;
            ty_cJSON *data = ty_cJSON_GetObjectItem(json, "data");
            // parse content and requestId
            node = ty_cJSON_GetObjectItem(data, "content");
            CHAR_T *content = node ? node->valuestring : "";
            node = ty_cJSON_GetObjectItem(data, "requestId");
            CHAR_T *request_id = node ? node->valuestring : "";
            // send interrupt
            // ai_proc_trigger_t *trigger = 
            // trigger.request_id = request_id;
            rt  = ty_ai_proc_event_send(llm, AI_PROC_INTERRUPT_EVENT, NULL, 0);
            rt |= ty_ai_proc_event_send(llm, AI_PROC_SKILL_EVENT, request_id, strlen(request_id));
            rt |= ty_ai_proc_event_send(llm, AI_PROC_TEXT_EVENT, content, strlen(content));
            rt |= ty_ai_proc_event_send(llm, AI_PROC_FINSH_EVENT, NULL, 0);
            if (OPRT_OK != rt) {
                TAL_PR_ERR("ty_ai_proc_event_send failed");
                return OPRT_COM_ERROR;
            }
        } else {
            TAL_PR_DEBUG("unknown action: %s", action->valuestring);
            return OPRT_INVALID_PARM;
        }
    }

    return OPRT_NOT_SUPPORTED;
}

static int ai_proc_event_cb(TUYA_SPEAKER_SERVICE_EVENT_INFO_S *info, VOID *user_data)
{
    ty_ai_proc_t *llm = (ty_ai_proc_t *)user_data;
    if (!llm) {  // 增加空指针检查
        TAL_PR_ERR("llm is NULL in ai_proc_event_cb");
        return -1;
    }
    ai_proc_msg_t msg = {0};

    // TAL_PR_DEBUG("ai_proc_event %d", info->event);
    msg.data     = info->data;
    msg.datalen  = info->dlen;

    if (info->event == AI_CHAT_EVENT_ASR_EMPTY) {
        tal_sw_timer_stop(llm->asr_timer);
        TAL_PR_DEBUG("asr result Empty");
        msg.event = AI_PROC_ASR_EMPTY;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
    } else if (info->event == AI_CHAT_EVENT_ASR_OK) {
        TAL_PR_DEBUG("asr result: %s", info->data);
        tal_sw_timer_stop(llm->asr_timer);
        msg.event = AI_PROC_ASR_OK;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        TAL_PR_DEBUG("llm %p, llm->output_cb: %p", llm, llm->output_cb);        
        tal_sw_timer_start(llm->tts_timer, LLM_TTS_TIMEOUT, TAL_TIMER_ONCE);
    } else if (info->event == AI_CHAT_EVENT_TTS_START) {
        TAL_PR_DEBUG("tts start");
        tal_sw_timer_stop(llm->tts_timer);
        msg.event = AI_PROC_TTS_START;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
    } else if (info->event == AI_CHAT_EVENT_TTS_DATA) {
        // TAL_PR_DEBUG("tts mid");
        msg.event = AI_PROC_TTS_DATA;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
    } else if (info->event == AI_CHAT_EVENT_TTS_STOP) {
        TAL_PR_DEBUG("tts stop");
        msg.event = AI_PROC_TTS_STOP;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
    } else if (info->event == AI_CHAT_EVENT_TEXT_STREAM_START) {
        TAL_PR_DEBUG("text start");
        msg.event = AI_PROC_TEXT_START;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
    } else if (info->event == AI_CHAT_EVENT_TEXT_STREAM_DATA) {
        // TAL_PR_DEBUG("text mid");
        msg.event = AI_PROC_TEXT_DATA;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
    } else if (info->event == AI_CHAT_EVENT_TEXT_STREAM_STOP) {
        TAL_PR_DEBUG("text stop");
        msg.event = AI_PROC_TEXT_STOP;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
    } else if (info->event == AI_CHAT_EVENT_EMOTION) {
        msg.event = AI_PROC_ASR_EMOJI;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        TAL_PR_DEBUG("emotion %s", info->data);
    } else if (info->event == AI_CHAT_EVENT_CHAT_BREAK) {
        tal_sw_timer_stop(llm->asr_timer);
        tal_sw_timer_stop(llm->tts_timer);
        msg.event = AI_PROC_CHAT_BREAK;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        TAL_PR_DEBUG("AI_CHAT_EVENT_CHAT_BREAK");
    } else if (info->event == AI_CHAT_EVENT_SERVER_VAD) {
        msg.event = AI_PROC_CHAT_BREAK;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        TAL_PR_DEBUG("AI_CHAT_EVENT_SERVER_VAD");
    } else if (info->event == AI_CHAT_EVENT_SKILL) {
        AI_CHAT_SKILL_T *skill = (AI_CHAT_SKILL_T *)msg.data;
        if (OPRT_OK == ai_proc_skill_process(llm, skill)) {
            // FIXME: only support ai trigger
            msg.event = AI_PROC_SKILL_TRIGGER;
            if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        }
    } else if (info->event == AI_CHAT_EVENT_PLAY_CTL_PLAY) {
        // 播放或继续播放
        msg.event = AI_PROC_PLAY_CTL_PLAY;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        TAL_PR_DEBUG("AI_CHAT_EVENT_PLAY_CTL_PLAY");
    }  else if (info->event == AI_CHAT_EVENT_PLAY_CTL_RESUME) {
        // 播放或继续播放
        msg.event = AI_PROC_PLAY_CTL_RESUME;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        TAL_PR_DEBUG("AI_CHAT_EVENT_PLAY_CTL_RESUME");
    } else if (info->event == AI_CHAT_EVENT_PLAY_CTL_PAUSE) {
        // 暂停或停止播放
        msg.event = AI_PROC_PLAY_CTL_PAUSE;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        TAL_PR_DEBUG("AI_CHAT_EVENT_PLAY_CTL_PAUSE");
    } else if (info->event == AI_CHAT_EVENT_PLAY_CTL_REPLAY) {
        // 重新播放
        msg.event = AI_PROC_PLAY_CTL_REPLAY;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        TAL_PR_DEBUG("AI_CHAT_EVENT_PLAY_CTL_REPLAY");
    } else if (info->event == AI_CHAT_EVENT_PLAY_CTL_NEXT ||
               info->event == AI_CHAT_EVENT_PLAY_CTL_SEQUENTIAL ||
               info->event == AI_CHAT_EVENT_PLAY_CTL_SEQUENTIAL_LOOP ||
               info->event == AI_CHAT_EVENT_PLAY_CTL_SINGLE_LOOP) {
        // 播放下一首或顺序播放或循环播放
        msg.event = AI_PROC_PLAY_CTL_NEXT;
        if (llm->output_cb) llm->output_cb(&msg, llm->user_data);
        TAL_PR_DEBUG("AI_CHAT_EVENT_PLAY_CTL_NEXT");
    }
    
    return 0;
}

#if defined(BM_RMS_VOLUME) && (BM_RMS_VOLUME == 1)

//简单IIR低通滤波
float iir_filter(int16_t input) {
    float alpha = 0.2f; // 滤波系数
    float y;
    
    tal_mutex_lock(rms_mutex);  // 加锁保护共享变量
    y = alpha * input + (1 - alpha) * y_prev;
    y_prev = y;
    tal_mutex_unlock(rms_mutex);  // 解锁
    
    return y;
}

// 计算音频帧的 RMS 音量
static float compute_rms_volume(const int16_t* samples, size_t num_samples) {
    if (samples == NULL || num_samples == 0) return 0.0f;
    // 每帧开始重置滤波状态，避免跨帧干扰
    tal_mutex_lock(rms_mutex);
    y_prev = 0.0f;
    tal_mutex_unlock(rms_mutex);

    double sum_squares = 0.0;
    float y = 0;
    for (size_t i = 0; i < num_samples; ++i) {
        y = iir_filter(samples[i]);
        sum_squares += (double)y * y;
    }

    double mean_square = sum_squares / num_samples;
    return (float)sqrt(mean_square);
}

static int map_volume_from_rms(float rms, int min_vol, int max_vol) {
    // 噪声底限：根据实际背景噪音调整（原30可能过高，可降低至10-20）
    static float noise_floor = 20.0f;  
    static bool initialized = false;
    static int last_volume = 0;
    static uint32_t frame_count = 0;
    static uint32_t noise_update_cnt = 0;  // 噪声底限更新计数器

    // 初始化：优化噪声底限计算（前3帧取最小RMS的1.2倍，避免误判小声音）
    if (!initialized) {
        noise_floor = fminf(noise_floor, rms);  // 取初始帧中的最小RMS
        frame_count++;
        if (frame_count >= 3) {
            // 限制噪声底限在10~25之间，避免过低或过高
            noise_floor = fminf(fmaxf(noise_floor * 1.2f, 10.0f), 25.0f);
            initialized = true;
            last_volume = min_vol;  // 初始化完成后设置初始音量
        }
        return min_vol;
    }

    // 定期更新噪声底限（每100帧）
    noise_update_cnt++;
    if (noise_update_cnt >= 100) {
        noise_update_cnt = 0;
        // 当前为静音，缓慢降低底限
        if (rms < noise_floor * 0.8f) {
            noise_floor = 0.9f * noise_floor + 0.1f * rms;
        }
        // 噪声变大，快速提高底限
        else if (rms > noise_floor * 2.0f) {
            noise_floor = 0.5f * noise_floor + 0.5f * rms;
        }
        // 限制噪声底限范围
        noise_floor = fminf(fmaxf(noise_floor, 10.0f), 50.0f);
    }

    // 静音判断：低于噪声底限视为静音
    if (rms < noise_floor) {
        last_volume = 0;
        return 0;
    }

    // 核心优化：按实际RMS范围调整分段阈值和映射关系
    int raw_volume;
    // 第一阶段：近距离小声（RMS≈100-400）→ 映射至10-30级
    if (rms <= 400.0f) {  
        // 100RMS→10级，400RMS→30级（斜率：20/300 ≈0.0667）
        raw_volume = 10 + (int)((rms - 100.0f) / 300.0f * 20.0f);
        raw_volume = CLAMP(raw_volume, 0, 30);  // 最低0级，最高30级
    }
    // 第二阶段：远距离大声（RMS≈400-1000）→ 映射至30-90级
    else if (rms <= 1000.0f) {  
        // 400RMS→30级，1000RMS→90级（斜率：60/600=0.1）
        raw_volume = 30 + (int)((rms - 400.0f) / 600.0f * 60.0f);
        raw_volume = CLAMP(raw_volume, 30, 90);
    }
    // 第三阶段：近距离大声（RMS>1000）→ 映射至90-100级
    else {  
        // 1000RMS→90级，1500RMS及以上→100级（快速封顶）
        raw_volume = 90 + (int)((rms - 1000.0f) / 500.0f * 10.0f);
        raw_volume = CLAMP(raw_volume, 90, 100);
    }

    // 平滑处理：根据RMS大小动态调整响应速度（小声音也能快速响应）
    float smooth_alpha;
    if (rms > 1000.0f) {
        smooth_alpha = 0.99f;  // 大声：实时响应
    } else if (rms > 400.0f) {
        smooth_alpha = 0.97f;  // 中大声：快速跟进
    } else {
        smooth_alpha = 0.95f;  // 小声：减少滞后（比原逻辑更灵敏）
    }
    int smoothed_volume = (int)(smooth_alpha * raw_volume + (1.0f - smooth_alpha) * last_volume);
    last_volume = smoothed_volume;

    return CLAMP(smoothed_volume, min_vol, max_vol);
}

#endif

static int ai_proc_audio_process(ty_ai_proc_t *llm,  ai_proc_msg_t *msg)
{
    int rt = OPRT_OK;
    STATIC BOOL_T is_init = FALSE;

    if (!is_init) {
        // init tuya ai chat
#if defined(ENABLE_APP_OPUS_ENCODER) && (ENABLE_APP_OPUS_ENCODER == 1)
        TY_AI_CHAT_UPLOAD_PARA_T upload_para = {
            .encoder = &g_tuya_ai_encoder_opus_ipc,
            .info = {
                .encode_type = AUDIO_CODEC_OPUS,
                .sample_rate = 16000,
                .channels = AUDIO_CHANNELS_MONO,
                .bits_per_sample = 16,
            },
            .tts_cfg = {
                .tts_overwrite = 1,
                .bit_rate = 64000, // 64kbps
                .sample_rate = 16000,
                .format = "mp3",
            },
        };
#else
        TY_AI_CHAT_UPLOAD_PARA_T upload_para = {
            .encoder = NULL,
            .info = {
                .encode_type = AUDIO_CODEC_PCM,
                .sample_rate = 16000,
                .channels = AUDIO_CHANNELS_MONO,
                .bits_per_sample = 16,
            },
            .tts_cfg = {
                .tts_overwrite = 1,
                .bit_rate = 64000, // 64kbps
                .sample_rate = 16000,
                .format = "mp3",
            },
        };
#endif
        TUYA_CALL_ERR_RETURN(tuya_ai_chat_proto_upload_init(&upload_para));
        is_init = TRUE;
    }

    //! 判断是否需要发送第一包
    if (!(llm->status & AI_PROC_AUDIO)) {
        llm->status |= AI_PROC_AUDIO;
        TAL_PR_NOTICE("AI_PROC_AUDIO START");
        TUYA_CALL_ERR_RETURN(tuya_ai_chat_proto_upload_start(true));
        TUYA_CALL_ERR_RETURN(tuya_ai_chat_proto_upload_data(AI_STREAM_START, NULL, 0));
    }

    if ((llm->status & AI_PROC_AUDIO) && msg->data && msg->datalen) {
        TUYA_CALL_ERR_RETURN(tuya_ai_chat_proto_upload_data(AI_STREAM_ING, msg->data, msg->datalen));

#if defined(BM_RMS_VOLUME) && BM_RMS_VOLUME == 1
        // 1. 计算样本数量
        size_t num_samples = msg->datalen / 2;
        if (num_samples > MAX_SAMPLES_PER_FRAME) {
            TAL_PR_WARN("samples exceed max size, truncating");
            num_samples = MAX_SAMPLES_PER_FRAME;
        }
        
        // 2. 转换为int16_t样本（考虑字节序）
        int16_t* samples_int16 = samples_buf;  // 使用静态缓冲区
        for (size_t i = 0; i < num_samples; i++) {
#ifdef AUDIO_LITTLE_ENDIAN
            samples_int16[i] = (int16_t)(msg->data[i*2] | (msg->data[i*2+1] << 8));
#else
            samples_int16[i] = (int16_t)((msg->data[i*2] << 8) | msg->data[i*2+1]);
#endif
        }
        
        // 3. 计算并映射音量
        float rms = compute_rms_volume(samples_int16, num_samples);
        int volume = map_volume_from_rms(rms, 0, 100);
        
        tal_mutex_lock(rms_mutex);
        if (bm_tts_volume < volume) {
            bm_tts_volume = volume;
        }
        tal_mutex_unlock(rms_mutex);
        
        // 4. 输出调试信息
        //TAL_PR_DEBUG("数据长度%d, rms:%f, 当前音量等级: %d", num_samples, rms, volume);
#endif

    }

    tal_sw_timer_start(llm->asr_timer, LLM_ASR_TIMEOUT, TAL_TIMER_ONCE);

    return OPRT_OK;
}


static int ai_proc_video_process(ty_ai_proc_t *llm,  ai_proc_msg_t *msg)
{
    int rt = OPRT_OK;
    uint32_t  read_size;

#if ENABLE_VIDEO_ONE_FRAME
    if (!(llm->status & AI_PROC_VIDEO)) {
        llm->status |= AI_PROC_VIDEO;
        TAL_PR_NOTICE("AI_PROC_VIDEO START");
        return tuya_ai_video_proto_upload_data(AI_STREAM_START, msg->data, msg->datalen);
    }

    if ((llm->status & AI_PROC_VIDEO)) {
        TAL_PR_NOTICE("AI_PROC_VIDEO DATA");
        TUYA_CALL_ERR_RETURN(tuya_ai_video_proto_upload_data(AI_STREAM_ING, msg->data, msg->datalen));
    }
#else
    tal_mutex_lock(llm->video_mutex);
    read_size = tuya_ring_buff_read(llm->video_ringbuf, llm->video_buf, MAX_INPUT_BUF_SIZE * 2);
    tal_mutex_unlock(llm->video_mutex);

    if (0 == read_size) {
        return OPRT_OK;
    }

    //! 判断是否需要发送第一包
    if (!(llm->status & AI_PROC_VIDEO)) {
        llm->status |= AI_PROC_VIDEO;
        TAL_PR_NOTICE("AI_PROC_VIDEO START");
        TUYA_CALL_ERR_RETURN(tuya_ai_video_proto_upload_data(AI_STREAM_START, llm->video_buf, read_size));
    }

    if ((llm->status & AI_PROC_VIDEO) && read_size) {
        TAL_PR_NOTICE("AI_PROC_VIDEO DATA");
        TUYA_CALL_ERR_RETURN(tuya_ai_video_proto_upload_data(AI_STREAM_ING, llm->video_buf, read_size));
    }
#endif

    return OPRT_OK;
}

static int ai_proc_text_process(ty_ai_proc_t *llm,  ai_proc_msg_t *msg)
{
    int rt = OPRT_OK;

    if (!llm || !msg) {  // 增加参数检查
        TAL_PR_ERR("invalid parameters in ai_proc_text_process");
        return OPRT_INVALID_PARM;
    }
    //! 判断是否需要发送第一包
    if (!(llm->status & (AI_PROC_TEXT | AI_PROC_SKILL))) {
        llm->status |= AI_PROC_TEXT;
        TUYA_CALL_ERR_RETURN(tuya_ai_chat_proto_upload_start_ext(true, msg->data));
        TUYA_CALL_ERR_RETURN(tuya_ai_text_proto_upload_data(AI_STREAM_START, NULL, 0));
        if (msg->event == AI_PROC_SKILL_EVENT) { //! msg->data = request_id
            return OPRT_OK;
        }
    }

    if ((llm->status & AI_PROC_TEXT) && msg->data && msg->datalen) {
        TUYA_CALL_ERR_RETURN(tuya_ai_text_proto_upload_data(AI_STREAM_ING, msg->data, msg->datalen));
    }

    return OPRT_OK;
}

static int ai_proc_finsh_process(ty_ai_proc_t *llm)
{
    int rt = OPRT_OK;

    if (!llm) {  // 增加参数检查
        TAL_PR_ERR("llm is NULL in ai_proc_finsh_process");
        return OPRT_INVALID_PARM;
    }

    if (llm->status & AI_PROC_AUDIO) {
        rt = tuya_ai_chat_proto_upload_stop();
        llm->status &= (~AI_PROC_AUDIO) ;
    }

    if (llm->status & AI_PROC_VIDEO) {
        rt |= tuya_ai_video_proto_stop();
        llm->status &= (~AI_PROC_VIDEO) ;
    }

    if (llm->status & AI_PROC_TEXT) {
        rt |= tuya_ai_text_proto_stop();
        llm->status &= (~AI_PROC_TEXT) ;
    }

    rt |= tuya_ai_chat_proto_end();

    tal_mutex_lock(llm->video_mutex);
    tuya_ring_buff_reset(llm->video_ringbuf);
    tal_mutex_unlock(llm->video_mutex);

    ai_proc_msg_t msg = {0};

    msg.event = (rt == OPRT_OK) ? AI_PROC_UPLOAD_DONE : AI_PROC_UPLOAD_FAIL;
    
    if (llm->output_cb) {  // 增加回调检查
        llm->output_cb(&msg, llm->user_data);
    } else {
        TAL_PR_WARN("output_cb is NULL for finish event");
    }

    return rt;
}



STATIC VOID ty_ai_proc_task(void* arg)
{
    int rt = OPRT_OK;
    ty_ai_proc_t *llm = (ty_ai_proc_t *)arg;
    ai_proc_msg_t     msg;

    if (!llm || !llm->event) {  // 增加参数检查
        TAL_PR_ERR("invalid parameters in ty_ai_proc_task");
        return;
    }

    UINT_T timeout = 0xFFFFFFFF;

    while(tal_thread_get_state(llm->task) == THREAD_STATE_RUNNING) {

        tal_queue_fetch(llm->event, &msg, &timeout);

        // TAL_PR_NOTICE("msg.event, %d", msg.event);
        switch (msg.event) {

        case AI_PROC_AUDIO_EVENT:
            // TAL_PR_NOTICE("AI_PROC_AUDIO_EVENT, %d", llm->status);
            ai_proc_audio_process(llm, &msg);
            break;
        
        case AI_PROC_VIDEO_EVENT:
            // TAL_PR_NOTICE("AI_PROC_VIDEO_EVENT, %d", llm->status);
            ai_proc_video_process(llm, &msg);
            break;
        
        case AI_PROC_TEXT_EVENT:
        case AI_PROC_SKILL_EVENT:
            // TAL_PR_NOTICE("AI_PROC_TEXT_EVENT, %d", llm->status);
            ai_proc_text_process(llm, &msg);
            break;

        case AI_PROC_FINSH_EVENT:
#if defined(BM_RMS_VOLUME) && BM_RMS_VOLUME == 1
            tal_mutex_lock(rms_mutex);
            TAL_PR_NOTICE("AI_PROC_FINSH_EVENT, status: %d, max volume: %d", llm->status, bm_tts_volume);
            bm_tts_volume = bm_tts_volume * 0.8 + 20;
            bm_set_vol(bm_tts_volume);
            bm_tts_volume = 0;
            tal_mutex_unlock(rms_mutex);
#endif
            ai_proc_finsh_process(llm);
            break;

        case AI_PROC_INTERRUPT_EVENT:
            TAL_PR_NOTICE("AI_PROC_INTERRUPT_EVENT, status: %d", llm->status);
            llm->status = 0;
            tal_sw_timer_stop(llm->asr_timer);
            tal_sw_timer_stop(llm->tts_timer);
            tuya_ai_chat_proto_interrupt();
            break;
        }

        if (msg.data && msg.datalen) {
            tkl_system_psram_free(msg.data);
        }
    }

    TAL_PR_NOTICE("ai llm exit...");
    tkl_thread_release(llm->task);
}


int ty_ai_proc_destroy(ty_ai_proc_t *llm)
{
    if (!llm) {
        return OPRT_OK;
    }

#if defined(BM_RMS_VOLUME) && BM_RMS_VOLUME == 1
    // 释放RMS相关互斥锁
    if (rms_mutex) {
        tal_mutex_release(rms_mutex);
        rms_mutex = NULL;
    }
#endif
    if (llm->video_buf) {
        tkl_system_psram_free(llm->video_buf);
        llm->video_buf = NULL;
    }

    if (llm->video_mutex) {
        tal_mutex_release(llm->video_mutex);
        llm->video_mutex = NULL;
    }

    if (llm->event) {
        tal_queue_free(llm->event);
        llm->event = NULL;
    }

    if (llm->asr_timer) {
        tal_sw_timer_delete(llm->asr_timer);
        llm->asr_timer = NULL;
    }

    // 释放环形缓冲区
    if (llm->video_ringbuf) {
        tuya_ring_buff_free(llm->video_ringbuf);
        llm->video_ringbuf = NULL;
    }
	
    if (llm->tts_timer) {
        tal_sw_timer_delete(llm->tts_timer);
        llm->tts_timer = NULL;
    }

    if (llm->task) {
        tal_thread_delete(llm->task);
		llm->task = NULL;
    }

    tal_free(llm);  // 释放llm结构体本身

    return OPRT_OK;
}


ty_ai_proc_t *ty_ai_proc_create(ty_ai_proc_cfg_t *cfg)
{

    int          rt = OPRT_OK;
    ty_ai_proc_t *llm;

    if (!cfg) {  // 增加参数检查
        TAL_PR_ERR("cfg is NULL in ty_ai_proc_create");
        return NULL;
    }
    TUYA_CHECK_NULL_RETURN(llm = tal_calloc(1, sizeof(ty_ai_proc_t)), NULL);
    llm->output_cb = cfg->output_cb;
    llm->user_data = cfg->user_data;
    llm->video_buf = tkl_system_psram_malloc(MAX_INPUT_BUF_SIZE*2);
    TUYA_CALL_ERR_GOTO((NULL == llm->video_buf), __failed);
    TUYA_CALL_ERR_GOTO(tuya_ring_buff_create(MAX_INPUT_RINGBUG_SIZE * 2, OVERFLOW_PSRAM_STOP_TYPE, &llm->video_ringbuf), __failed);
    TUYA_CALL_ERR_GOTO(tal_mutex_create_init(&llm->video_mutex), __failed);
    TUYA_CALL_ERR_GOTO(tal_queue_create_init(&llm->event, sizeof(ai_proc_msg_t), 100), __failed);
    TUYA_CALL_ERR_GOTO(tal_sw_timer_create(ai_proc_asr_timeout, llm, &llm->asr_timer), __failed);
    if (llm->asr_timer == NULL) {
        TAL_PR_ERR("asr_timer create failed");
        goto __failed;
    }
    TUYA_CALL_ERR_GOTO(tal_sw_timer_create(ai_proc_tts_timeout, llm, &llm->tts_timer), __failed);
    if (llm->tts_timer == NULL) {
        TAL_PR_ERR("tts_timer create failed");
        goto __failed;
    }
#if defined(BM_RMS_VOLUME) && BM_RMS_VOLUME == 1
    // 初始化RMS相关互斥锁
    TUYA_CALL_ERR_GOTO(tal_mutex_create_init(&rms_mutex), __failed);
#endif

    TAL_PR_DEBUG("llm %p, llm->output_cb: %p", llm, llm->output_cb);

    return llm;

__failed:
    ty_ai_proc_destroy(llm);

    return NULL;
}

int ty_ai_proc_start(ty_ai_proc_t *llm)
{
    int rt = OPRT_OK;
    if (!llm) {  // 增加参数检查
        TAL_PR_ERR("llm is NULL in ty_ai_proc_start");
        return OPRT_INVALID_PARM;
    }

    TUYA_CALL_ERR_RETURN(tuya_speaker_service_event_register(DEF_STR_EVENT_AI_CHAT, ai_proc_event_cb, llm));

    //! start thread
    THREAD_CFG_T task_cfg = {1024 * 8, THREAD_PRIO_1, "ty_ai_proc"};
    TUYA_CALL_ERR_LOG(tal_thread_create_and_start(&llm->task, 
                       NULL, 
                       NULL, 
                       ty_ai_proc_task, 
                       llm, 
                       &task_cfg));

    return rt;
}
