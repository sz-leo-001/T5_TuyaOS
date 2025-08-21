#ifndef __TUYA_AI_CHAT_PROTOCOL_H__
#define __TUYA_AI_CHAT_PROTOCOL_H__

#include "tuya_cloud_types.h"
#include "tuya_cloud_com_defs.h"
#include "tuya_ai_protocol.h"
#include "tuya_ai_encoder.h"
#include "tuya_ai_chat_parse.h"

#ifdef __cplusplus
extern "C" {
#endif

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
    VOID (*tuya_ai_chat_playtts)(TUYA_AI_CHAT_PLAYTTS_T *tts, VOID *userdata);
    VOID (*tuya_ai_chat_tts_stream)(TUYA_AI_CHAT_STREAM_E type, UCHAR_T *data, INT_T len, VOID *user_data);
    VOID (*tuya_ai_chat_text_stream)(TUYA_AI_CHAT_STREAM_E type, UCHAR_T *data, INT_T len, VOID *user_data);
    VOID (*tuya_ai_chat_event)(AI_EVENT_TYPE event, AI_EVENT_ID event_id, VOID *user_data);
    VOID *user_data;
} TUYA_AI_CHAT_CBS_T;

// tts.order.supports
typedef struct {
    UINT8_T tts_overwrite;      // tts.order.supports cfg overwrite, default is 0
    UINT32_T bit_rate;          // bit rate in bps, default is 16000, set 48000 or 64000 to reduce latency in poor network conditions
    UINT32_T sample_rate;       // sample rate in Hz, default is 16000
    CONST CHAR_T *format;       // default is "mp3", set to "opus" if your player supports opus decoding
} TY_AI_CHAT_TTS_CFG_T;

typedef struct {
    TUYA_AI_ENCODER_T *encoder;     // encoder handle
    TUYA_AI_ENCODER_INFO_T info;    // encoder info
    TY_AI_CHAT_TTS_CFG_T tts_cfg;   // tts configuration
} TY_AI_CHAT_UPLOAD_PARA_T;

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

OPERATE_RET tuya_ai_chat_proto_upload_init(TY_AI_CHAT_UPLOAD_PARA_T *para);

OPERATE_RET tuya_ai_chat_proto_upload_start_ext(BOOL_T enable_vad, CHAR_T *event_id);

OPERATE_RET tuya_ai_chat_proto_upload_start(BOOL_T enable_vad);

OPERATE_RET tuya_ai_chat_proto_upload_data(AI_STREAM_TYPE type, UCHAR_T *data, UINT_T len);
OPERATE_RET tuya_ai_chat_proto_upload_stop(VOID);

OPERATE_RET tuya_ai_video_proto_upload_data(AI_STREAM_TYPE type, CHAR_T *data, UINT_T len);
OPERATE_RET tuya_ai_video_proto_stop(VOID);

OPERATE_RET tuya_ai_text_proto_upload_data(AI_STREAM_TYPE type, CHAR_T *data, UINT_T len);
OPERATE_RET tuya_ai_text_proto_stop(VOID);

OPERATE_RET tuya_ai_chat_proto_end(VOID);

OPERATE_RET tuya_ai_chat_proto_request_alert(CONST CHAR_T *prompt);

OPERATE_RET tuya_voice_proto_get_tts_text(CHAR_T *str);

OPERATE_RET tuya_ai_chat_proto_request_next(INT_T id);

#ifdef __cplusplus
}
#endif

#endif  /* __TUYA_AI_CHAT_PROTOCOL_H__ */
