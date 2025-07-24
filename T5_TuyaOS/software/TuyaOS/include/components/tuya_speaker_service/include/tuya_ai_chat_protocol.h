#ifndef __TUYA_AI_CHAT_PROTOCOL_H__
#define __TUYA_AI_CHAT_PROTOCOL_H__

#include "tuya_cloud_types.h"
#include "tuya_cloud_com_defs.h"
#include "tuya_ai_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    TUYA_AI_CHAT_HTTP_GET,
    TUYA_AI_CHAT_HTTP_POST,
    TUYA_AI_CHAT_HTTP_PUT,
    TUYA_AI_CHAT_HTTP_INVALD
} TUYA_AI_CHAT_HTTP_METHOD_E;

typedef enum {
    TUYA_AI_CHAT_TASK_NORMAL = 0,     //music story ...
    TUYA_AI_CHAT_TASK_CLOCK = 1,
    TUYA_AI_CHAT_TASK_ALERT = 2,
    TUYA_AI_CHAT_TASK_RING_TONE = 3,
    TUYA_AI_CHAT_TASK_CALL = 4,
    TUYA_AI_CHAT_TASK_CALL_TTS = 5,
    TUYA_AI_CHAT_TASK_INVALD
} TUYA_AI_CHAT_TASK_TYPE_E;

typedef enum {
    TUYA_AI_CHAT_AUDIO_FORMAT_WAV = 0,
    TUYA_AI_CHAT_AUDIO_FORMAT_MP3 = 1,
    TUYA_AI_CHAT_AUDIO_FORMAT_SPEEX = 2,
    TUYA_AI_CHAT_AUDIO_FORMAT_AAC = 3,
    TUYA_AI_CHAT_AUDIO_FORMAT_AMR = 4,
    TUYA_AI_CHAT_AUDIO_FORMAT_M4A = 5,
    TUYA_AI_CHAT_AUDIO_FORMAT_PCM = 6,             //for speaker stream data play
    TUYA_AI_CHAT_AUDIO_FORMAT_OPUS = 7,
    TUYA_AI_CHAT_AUDIO_FORMAT_FLAC = 8,
    TUYA_AI_CHAT_AUDIO_FORMAT_M3U8 = 9,
    TUYA_AI_CHAT_AUDIO_FORMAT_M4B = 10,
    TUYA_AI_CHAT_AUDIO_FORMAT_ULAW = 11,
    TUYA_AI_CHAT_AUDIO_FORMAT_OGGOPUS = 12,
    TUYA_AI_CHAT_AUDIO_FORMAT_INVALD
} TUYA_AI_CHAT_AUDIO_FORMAT_E;

typedef enum {
    TUYA_AI_CHAT_CODE_CLOUD_SENT_COMMAND,            //云端正确下发指令，被控制设备正常返回状态
    TUYA_AI_CHAT_CODE_CLOUD_NOT_SENT_COMMAND,        //云端识别了指令，但是没有下发指令
    TUYA_AI_CHAT_CODE_CLOUD_NOT_IDENTIFY,            //未识别语音
    TUYA_AI_CHAT_CODE_CLOUD_DEVICE_NOT_RESPONSE,     //云端下发了指令，被控制设备未返回状态
} TUYA_AI_CHAT_PROCESS_CODE_E;

typedef struct {
    UINT_T                      id;
    CHAR_T                     *url;
    INT64_T                     length;
    INT64_T                     duration;
    AI_AUDIO_CODEC_TYPE         format;
    CHAR_T                     *artist;
    CHAR_T                     *song_name;
    CHAR_T                     *audio_id;
    CHAR_T                     *img_url;
} TUYA_AI_CHAT_MUSIC_SRC_T;

typedef struct {
    CHAR_T                      action[32];   // play/next/prev/resume/
    BOOL_T                      has_tts;     // 需要tts播放完后才能播放media
    INT_T                       src_cnt;
    TUYA_AI_CHAT_MUSIC_SRC_T    *src_array;
} TUYA_AI_CHAT_MUSIC_T;

// emotion info
typedef struct {
    UINT8_T emo_cnt;
    CHAR_T **text;
    CHAR_T **emotion;
} TUYA_AI_CHAT_EMO_T;

typedef enum {
    TUYA_AI_CHAT_STREAM_START,
    TUYA_AI_CHAT_STREAM_DATA,
    TUYA_AI_CHAT_STREAM_STOP,
    TUYA_AI_CHAT_STREAM_ABORT,
} TUYA_AI_CHAT_STREAM_E;

typedef struct {
    VOID (*tuya_ai_chat_play_music)(TUYA_AI_CHAT_MUSIC_T *music, VOID *user_data);
    VOID (*tuya_ai_chat_play_emo)(TUYA_AI_CHAT_EMO_T *emo, VOID *user_data);
    VOID (*tuya_ai_chat_custom)(CONST CHAR_T *type, ty_cJSON *json, VOID *user_data);
    VOID (*tuya_ai_chat_tts_stream)(TUYA_AI_CHAT_STREAM_E type, UCHAR_T *data, INT_T len, VOID *user_data);
    VOID (*tuya_ai_chat_text_stream)(TUYA_AI_CHAT_STREAM_E type, UCHAR_T *data, INT_T len, VOID *user_data);
    VOID (*tuya_ai_chat_event)(AI_EVENT_TYPE event, AI_EVENT_ID event_id, VOID *user_data);
    VOID *user_data;
} TUYA_AI_CHAT_CBS_T;

OPERATE_RET tuya_ai_chat_proto_init(TUYA_AI_CHAT_CBS_T *cbs);

OPERATE_RET tuya_ai_chat_proto_deinit(VOID);

OPERATE_RET tuya_ai_chat_proto_audio_report_progress(IN UINT_T id, IN UINT_T offset, IN UINT_T total);

OPERATE_RET tuya_ai_chat_proto_audio_request_next(IN UINT_T id, BOOL_T need_tts);

OPERATE_RET tuya_ai_chat_proto_audio_request_prev(IN UINT_T id, BOOL_T need_tts);

OPERATE_RET tuya_ai_chat_proto_audio_request_current(VOID);

OPERATE_RET tuya_ai_chat_proto_audio_request_playmusic(VOID);

OPERATE_RET tuya_ai_chat_proto_audio_collect(IN UINT_T id);

OPERATE_RET tuya_ai_chat_proto_tts_complete_report(IN CONST CHAR_T *callback_val);

OPERATE_RET tuya_ai_chat_proto_tts_get(IN CONST CHAR_T *tts_content);

OPERATE_RET tuya_ai_chat_proto_start(VOID);

OPERATE_RET tuya_ai_chat_proto_stop(VOID);

OPERATE_RET tuya_ai_chat_proto_get_tts_text(IN CONST CHAR_T *p_tts_text);

OPERATE_RET tuya_ai_chat_proto_get_tts_audio(IN CONST CHAR_T *p_session_id, IN CONST CHAR_T *p_tts_text, IN CONST CHAR_T *p_declaimer);

BOOL_T tuya_ai_chat_proto_is_online(VOID);

VOID tuya_ai_chat_proto_disconnect(VOID);

OPERATE_RET tuya_ai_chat_proto_interrupt(VOID);

OPERATE_RET tuya_ai_chat_proto_upload_start(BOOL_T enable_vad);

OPERATE_RET tuya_ai_chat_proto_upload_data(AI_STREAM_TYPE type, UCHAR_T *data, UINT_T len);
OPERATE_RET tuya_ai_chat_proto_upload_stop(VOID);

OPERATE_RET tuya_ai_video_proto_upload_data(AI_STREAM_TYPE type, CHAR_T *data, UINT_T len);
OPERATE_RET tuya_ai_video_proto_stop(VOID);

OPERATE_RET tuya_ai_chat_proto_end(VOID);

OPERATE_RET tuya_voice_proto_get_tts_text(CHAR_T *str);

OPERATE_RET tuya_ai_chat_proto_request_next(INT_T id);

#ifdef __cplusplus
}
#endif

#endif  /* __TUYA_AI_CHAT_PROTOCOL_H__ */
