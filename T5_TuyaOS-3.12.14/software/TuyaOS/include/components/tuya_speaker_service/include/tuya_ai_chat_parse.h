#ifndef __TUYA_AI_CHAT_PARSE_H__
#define __TUYA_AI_CHAT_PARSE_H__

#include "tuya_cloud_types.h"
#include "tuya_cloud_com_defs.h"
#include "tuya_ai_protocol.h"
#include "ty_cJSON.h"
#include "smart_frame.h"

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
    TUYA_AI_CHAT_AUDIO_FORMAT_E format;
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

typedef BYTE_T TUYA_AI_CHAT_TTS_TYPE_E;
#define TUYA_AI_CHAT_TTS_TYPE_NORMAL                0x00
#define TUYA_AI_CHAT_TTS_TYPE_ALERT                 0x01
#define TUYA_AI_CHAT_TTS_TYPE_CALL                  0x02

typedef struct {
    CHAR_T                        *url;
    CHAR_T                        *req_body;
    TUYA_AI_CHAT_HTTP_METHOD_E     http_method;
    AI_AUDIO_CODEC_TYPE            format;
    TUYA_AI_CHAT_TTS_TYPE_E        tts_type;
    INT_T                          duration;
} TUYA_AI_CHAT_TTS_T;

typedef struct {
    TUYA_AI_CHAT_TTS_T      tts;
    TUYA_AI_CHAT_TTS_T      bg_music;
} TUYA_AI_CHAT_PLAYTTS_T;

OPERATE_RET tuya_ai_chat_parse_emo(ty_cJSON *json, TUYA_AI_CHAT_EMO_T **emo);

VOID tuya_ai_chat_parse_emo_free(TUYA_AI_CHAT_EMO_T *emo);

OPERATE_RET tuya_ai_chat_parse_music(ty_cJSON *json, TUYA_AI_CHAT_MUSIC_T **media);

VOID tuya_ai_chat_parse_music_free(TUYA_AI_CHAT_MUSIC_T *media);

VOID tuya_ai_chat_parse_music_dump(TUYA_AI_CHAT_MUSIC_T *music);

OPERATE_RET tuya_ai_chat_parse_playcontrol(ty_cJSON *json, TUYA_AI_CHAT_MUSIC_T **music);

OPERATE_RET tuya_ai_chat_parse_playtts(CONST CHAR_T *action, ty_cJSON *json, TUYA_AI_CHAT_PLAYTTS_T **playtts);

OPERATE_RET tuya_ai_chat_parse_playtts_free(TUYA_AI_CHAT_PLAYTTS_T *playtts);

OPERATE_RET tuya_ai_chat_parse_devicecontrol(ty_cJSON *json, ty_cJSON **dp_json);

#ifdef __cplusplus
}
#endif

#endif  /* __TUYA_AI_CHAT_PARSE_H__ */
