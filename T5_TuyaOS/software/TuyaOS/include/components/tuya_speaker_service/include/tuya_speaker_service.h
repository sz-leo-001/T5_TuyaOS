/**
 * @file tuya_speaker_service.h
 * @author baijue.huang@tuya.com
 * @brief tuya speaker service
 * @version 0.1
 * @date 2022-7-20
 * 
 * @copyright Copyright (c) 2022
 * 
 */

#ifndef __TUYA_SPEAKER_SERVICE_H__
#define __TUYA_SPEAKER_SERVICE_H__

/***********************************************************************
 ** INCLUDE                                                           **
 **********************************************************************/
#include "tuya_cloud_types.h"
#include "tuya_cloud_com_defs.h"
#include "tuya_audio_player.h"
#include "tuya_ai_chat_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

/***********************************************************************
 ** CONSTANT ( MACRO AND ENUM )                                       **
 **********************************************************************/
typedef enum {
    AI_CHAT_EVENT_ASR_EMPTY = 0,
    AI_CHAT_EVENT_ASR_OK,
    AI_CHAT_EVENT_ASR_ERROR,
    AI_CHAT_EVENT_TTS_PRE,
    AI_CHAT_EVENT_TTS_START,
    AI_CHAT_EVENT_TTS_DATA,
    AI_CHAT_EVENT_TTS_STOP,
    AI_CHAT_EVENT_TTS_ABORT,
    AI_CHAT_EVENT_TTS_ERROR,
    AI_CHAT_EVENT_VAD_TIMEOUT,
    AI_CHAT_EVENT_TEXT_STREAM_START,
    AI_CHAT_EVENT_TEXT_STREAM_DATA,
    AI_CHAT_EVENT_TEXT_STREAM_STOP,
    AI_CHAT_EVENT_TEXT_STREAM_ABORT,
    AI_CHAT_EVENT_EMOTION,
    AI_CHAT_EVENT_LLM_EMOTION,
    AI_CHAT_EVENT_SKILL,
    AI_CHAT_EVENT_CHAT_BREAK,
    AI_CHAT_EVENT_SERVER_VAD,
    AI_CHAT_EVENT_PLAY_CTL_PLAY,
    AI_CHAT_EVENT_PLAY_CTL_RESUME,
    AI_CHAT_EVENT_PLAY_CTL_PAUSE,
    AI_CHAT_EVENT_PLAY_CTL_REPLAY,
    AI_CHAT_EVENT_PLAY_CTL_PREV,
    AI_CHAT_EVENT_PLAY_CTL_NEXT,
    AI_CHAT_EVENT_PLAY_CTL_SEQUENTIAL,
    AI_CHAT_EVENT_PLAY_CTL_SEQUENTIAL_LOOP,
    AI_CHAT_EVENT_PLAY_CTL_SINGLE_LOOP,
    AI_CHAT_EVENT_PLAY_CTL_END,
} AI_CHAT_EVENT_TYPE_E;

typedef struct {
    CONST CHAR_T *type;
    ty_cJSON *json;
} AI_CHAT_SKILL_T;

/** *******************************************************************
 * @brief : speaker service bussniss interface for common base: register/unregister event.
 */
#define DEF_STR_EVENT_MUSIC                 "event.play.music"
#define DEF_STR_EVENT_TTS                   "event.play.tts"
#define DEF_STR_EVENT_BGM                   "event.play.bgm"
#define DEF_STR_EVENT_VOIP_DOWNLINK         "event.voip.downlink"
#define DEF_STR_EVENT_THING_CONFIG          "event.thing.config"
#define DEF_STR_EVENT_DND_MODE              "event.dnd.mode"
#define DEF_STR_EVENT_NICK_NAME             "event.nick.name"
#define DEF_STR_EVENT_CALL_INFO             "event.call.info"
#define DEF_STR_EVENT_LIST_UPDATE           "event.list.update"
#define DEF_STR_EVENT_EXTRA_EXPANSION       "event.extra.expansion"
#define DEF_STR_EVENT_AI_CHAT               "event.ai.chat"
#define DEF_STR_EVENT_ARRAY() {                                     \
    DEF_STR_EVENT_MUSIC,                                            \
    DEF_STR_EVENT_TTS,                                              \
    DEF_STR_EVENT_BGM,                                              \
    DEF_STR_EVENT_VOIP_DOWNLINK,                                    \
    DEF_STR_EVENT_THING_CONFIG,                                     \
    DEF_STR_EVENT_DND_MODE,                                         \
    DEF_STR_EVENT_NICK_NAME,                                        \
    DEF_STR_EVENT_CALL_INFO,                                        \
    DEF_STR_EVENT_LIST_UPDATE,                                      \
    DEF_STR_EVENT_EXTRA_EXPANSION,                                  \
    DEF_STR_EVENT_AI_CHAT,                                          \
}

/***********************************************************************
 ** STRUCT                                                            **
 **********************************************************************/

/** ********************************************************************
 * @brief       : speaker service bussniss interface for HAL adapter
 */

typedef struct speaker_service_hal {
    /** ************************************************************
     * @brief   HAL speaker service HAL adapter user context.
     */
    VOID       *user_data;

    /** ************************************************************
     * @brief   HAL volume control functions for initialization.
     * @param[in]   self: struct speaker_service_hal handle pointer.
     * @return  OPERATE_RET
     */
    OPERATE_RET (*volume_init)(struct speaker_service_hal *self);

    /**
     * @brief   HAL volume control functions for deinitialization.
     * @param[in]   self: struct speaker_service_hal handle pointer.
     * @return  OPERATE_RET
     */
    OPERATE_RET (*volume_deinit)(struct speaker_service_hal *self);

    /**
     * @brief   HAL volume control functions for set volume.
     * @param[in]   self: struct speaker_service_hal handle pointer.
     * @param[in]   volume: volume value. rang 0 ~ 100.
     * @return  OPERATE_RET
     */
    OPERATE_RET (*volume_set)(struct speaker_service_hal *self, INT_T volume);

    /**
     * @brief   HAL volume control functions for get volume.
     * @param[in]   self: struct speaker_service_hal handle pointer.
     * @return  INT_T, volume value. Less than zaro is error. rang 0 ~ 100.
     */
    INT_T       (*volume_get)(struct speaker_service_hal *self);

} TUYA_SPEAKER_SERVICE_HAL_S;

/** *******************************************************************
 * @brief       : speaker service bussniss interface for data
 */
typedef enum {
    TUYA_SPEAKER_SERVICE_CAP_LOCAL_ASR = (1 << 0),
    TUYA_SPEAKER_SERVICE_CAP_LAN_SCENE = (1 << 1),
} TUYA_SPEAKER_SERVICE_CAPABILITY_E;

typedef struct speaker_service_config {
    UINT_T                       event_max_size; /*!< Config event register number maximum */
    TUYA_SPEAKER_SERVICE_HAL_S  *platform_hal;   /*!< Config external volume control & playback HAL object instance */
    TUYA_AI_CHAT_CBS_T          *cbs;            /*!< Config AI chat protocol callback functions */
} TUYA_SPEAKER_SERVICE_CONFIG_S;

typedef struct speaker_service_event_info {
    INT_T                        event;          /*!< Event type enum, means player' source event type enum. Less than zero is invalid! */
    CHAR_T                      *estr;           /*!< Event subscribe string, associate event register `estr`. */
    VOID                        *data;           /*!< Event data, maybe `enum` or `string`/`cJSON_object`/`struct` etc. pointer */
    INT_T                        dlen;           /*!< Event data length */
} TUYA_SPEAKER_SERVICE_EVENT_INFO_S;

/**
 * @brief       : speaker service event callback function.
 * @param[out]  info: speaker service event info. TUYA_SPEAKER_SERVICE_EVENT_INFO_S pointer.
 * @param[out]  user_data: user context, associate event register `user_data`.
 * @return      OPERATE_RET
 */
typedef OPERATE_RET (*SPEAKER_SERVICE_EVENT_CB) (TUYA_SPEAKER_SERVICE_EVENT_INFO_S *info, VOID *user_data);

/** ****************************************************************************
 * @brief       : speaker service bussniss interface for uplink protocol service
 */

typedef enum uplink_report_type {
    TUYA_SPEAKER_SERVICE_REPORT_TYPE_NONE = -1,

    /**
     * @brief : speaker service thing config control & report
     */
    TUYA_SPEAKER_SERVICE_REPORT_TYPE_THING_CONFIG_START,
    TUYA_SPEAKER_SERVICE_REPORT_TYPE_THING_CONFIG_STOP,
    TUYA_SPEAKER_SERVICE_REPORT_TYPE_THING_CONFIG_REJECT,
    TUYA_SPEAKER_SERVICE_REPORT_TYPE_THING_CONFIG_ACCESS_COUNT,

    /**
     * @brief : speaker service wakeup nick name report
     */
    TUYA_SPEAKER_SERVICE_REPORT_TYPE_NICK_NAME,

    /**
     * @brief : speaker service DND mode (do not disturb mode) report
     */
    TUYA_SPEAKER_SERVICE_REPORT_TYPE_DND_MODE,

    /**
     * @brief : speaker service device status (work status) report
     */
    TUYA_SPEAKER_SERVICE_REPORT_TYPE_DEVICE_STATUS,


    TUYA_SPEAKER_SERVICE_REPORT_TYPE_MAX,
} TUYA_SPEAKER_SERVICE_REPORT_TYPE_E;

/**
 * @brief       : speaker service downlink & uplink protocol data structure
 * @note        : `Request` is means `cloud -> device`, `Respond` is means `device -> cloud`.
 *                          Use specific data to obtain or introduce on demand.
 */
typedef struct speaker_service_proto_data {
    BOOL_T  native_result;              /*!< Respond downlink process action native result, bool */

    INT_T   device_status;              /*!< Respond device status (work status), 101: `Normal`, 102: `Call`, 103: `BtPlayMedia`, number */

    INT_T   thing_config_mode;          /*!< Request thing config mode, 0: `Start`, 1: `Stop`, number */
    CHAR_T *thing_config_token;         /*!< Request thing config token, string */
    UINT_T  thing_config_timeout;       /*!< Request thing config native action timeout, unit seconds, number */
    INT_T   thing_config_access_count;  /*!< Request & Respond thing config total access count, number */

    BOOL_T  dnd_mode_is_enable;         /*!< Request DND mode (do not disturb mode) enable, TRUE: enable, FALSE: disable, bool */
    CHAR_T *dnd_mode_start_time;        /*!< Request DND mode (do not disturb mode) set start time, format `hh:mm:ss`, string */
    CHAR_T *dnd_mode_stop_time;         /*!< Request DND mode (do not disturb mode) set stop time, format `hh:mm:ss`, string */
    INT_T   dnd_mode_timestamp;         /*!< Request & Respond DND mode (do not disturb mode) protocol timestamp, number */

    CHAR_T *nick_name;                  /*!< Request & Respond wakeup nick name (chinese) description, string */
    CHAR_T *nick_name_pinyin;           /*!< Request & Respond wakeup nick name (chinese) pinyin, string */
    INT_T   nick_name_mode;             /*!< Request & Respond wakeup nick name operate: 0: setting; 1: delete; number */

    CHAR_T *call_target_id;             /*!< Request & call phone v2 call device target id */
    CHAR_T *call_target_name;           /*!< Request & call phone v2 call device target name */
    INT_T   call_type;                  /*!< Request & call phone v2 call device target type: 0:device, 1:app */
    BOOL_T  call_need_wait_tts_finish;  /*!< Request & call phone v2 call wait for tts finish: false: not need, true:need */       

    CHAR_T     *type;                   /*!< Request extra or customize type, string */
    ty_cJSON   *json;                   /*!< Request object instance data under the type, cJSON object pointer */

} TUYA_SPEAKER_SERVICE_PROTO_DATA_S;

typedef struct {
    INT_T                        duration;            /*!< 歌曲 音频时长，单位：毫秒 */
    INT_T                        size;                /*!< 歌曲 音频大小 */
    CHAR_T                       song_name[128];      /*!< 歌曲 名称 */
    CHAR_T                       artist[64];          /*!< 歌曲 歌手名字 */
    INT_T                        audio_id;            /*!< 歌曲 id， -888 表示本地播放*/
    CHAR_T                       audioId[32];         /*!< 专辑内的音频ID，云端音乐才有*/
    CHAR_T                      *img_url;             /*!< 歌曲 图片，本地播放为NULL*/
} TUYA_SPEAKER_SERVICE_MUSIC_INFO_S;

typedef struct {
    TUYA_PLAYER_STATE_E          state;
    INT_T                        pause_flag;
} TUYA_SPEAKER_SERVICE_STATE_S;

/***********************************************************************
 ** VARIABLE                                                          **
 **********************************************************************/

/***********************************************************************
 ** FUNCTON                                                           **
 **********************************************************************/

/** ********************************************************************
 * @brief       : speaker service bussniss interface for common base: init, deinit.
 */

OPERATE_RET tuya_speaker_service_init(CONST TUYA_SPEAKER_SERVICE_CONFIG_S *cfg);
OPERATE_RET tuya_speaker_service_deinit(VOID);

/**
 * @brief       : register/unregister speaker service event. aka Published & Subscribe.
 * @note        : `estr` format:
 *
 *                  "event.play.music"      => music play event callback
 *                      TUYA_SPEAKER_SERVICE_EVENT_INFO_S -> data is player `event enum`.
 *
 *                  "event.play.tts"        => tts play event callback
 *                      TUYA_SPEAKER_SERVICE_EVENT_INFO_S -> data is tts `event enum`.
 *
 *                  "event.voip.downlink"   => voip downlink play event callback
 *                      TUYA_SPEAKER_SERVICE_EVENT_INFO_S -> data is tts `event enum`.
 *
 *                  "event.thing.config"    => thing config event callback
 *                      TUYA_SPEAKER_SERVICE_EVENT_INFO_S -> data is `TUYA_SPEAKER_SERVICE_PROTO_DATA_S` -> `thing_config_*` field.
 *
 *                  "event.dnd.mode"        => dnd mode event callback
 *                      TUYA_SPEAKER_SERVICE_EVENT_INFO_S -> data is `TUYA_SPEAKER_SERVICE_PROTO_DATA_S` -> `dnd_mode_*` field.
 *
 *                  "event.nick.name"       => nick name event callback
 *                      TUYA_SPEAKER_SERVICE_EVENT_INFO_S -> data is `TUYA_SPEAKER_SERVICE_PROTO_DATA_S` -> `nick_name_*` field.
 *
 *                  "event.extra.expansion"     => support more custom made or expansion event callback
 *                      TUYA_SPEAKER_SERVICE_EVENT_INFO_S -> data is `TUYA_SPEAKER_SERVICE_PROTO_DATA_S` -> `type` + `json` field.
 *                      `type` = ${custom made}.
 *                      SPEC: `type` = syncDialogText. `type` = deviceNetConfigLock. etc.
 */
OPERATE_RET tuya_speaker_service_event_register(CONST CHAR_T *estr, SPEAKER_SERVICE_EVENT_CB cb, VOID *user_data);
OPERATE_RET tuya_speaker_service_event_unregister(CONST CHAR_T *estr, SPEAKER_SERVICE_EVENT_CB cb);

/** ****************************************************************************
 * @brief       : speaker service bussniss interface for music play service
 */

OPERATE_RET tuya_speaker_service_start(VOID);
OPERATE_RET tuya_speaker_service_replay(VOID);
OPERATE_RET tuya_speaker_service_pause(INT_T pause_flag);
OPERATE_RET tuya_speaker_service_resume(INT_T resume_flag);
OPERATE_RET tuya_speaker_service_stop(VOID);
OPERATE_RET tuya_speaker_service_next(VOID);
OPERATE_RET tuya_speaker_service_prev(VOID);
OPERATE_RET tuya_speaker_service_next_no_tts(VOID);
OPERATE_RET tuya_speaker_service_prev_no_tts(VOID);
OPERATE_RET tuya_speaker_service_clear_music_list(VOID);
OPERATE_RET tuya_speaker_service_get_current_music_info(TUYA_SPEAKER_SERVICE_MUSIC_INFO_S *info);
OPERATE_RET tuya_speaker_service_toggle(INT_T flag);
OPERATE_RET tuya_speaker_service_toggle_without_cloud_request(INT_T flag);
BOOL_T      tuya_speaker_service_is_playing(VOID);
OPERATE_RET tuya_speaker_service_get_current_state(TUYA_SPEAKER_SERVICE_STATE_S *state);


// 下面三个music相关接口， 单位为ms, 只在配置ffmpeg下生效， 非ffmpeg勿扰
OPERATE_RET tuya_speaker_service_music_seek(INT64_T offset_ms);

INT64_T tuya_speaker_service_get_music_progress(VOID);
typedef OPERATE_RET (*MUSIC_PLAYER_PROGRESS_CB)(INT64_T durations, INT64_T progress);
OPERATE_RET tuya_speaker_service_set_music_progress_cb(MUSIC_PLAYER_PROGRESS_CB progress_cb);

// 播放本地音乐接口
/** ****************************************************************************
 * @brief       : 设置上一首，下一首回调接口， prev：上一首回调， next：下一首回调
 */
typedef OPERATE_RET (*MUSIC_LOCAL_PREV_NEXT_CB)(VOID);
OPERATE_RET tuya_speaker_service_set_local_prev_next_cb(MUSIC_LOCAL_PREV_NEXT_CB prev, MUSIC_LOCAL_PREV_NEXT_CB next);
/** ****************************************************************************
 * @brief       : 播放接口
 *           url:播放的文件路径，不可以为空
 *           song_name：歌曲名称，没有可以设置为NULL
 *           artist：歌曲作者，没有可以设置为NULL
 *           format：歌曲格式，需要具体的格式，格式对应值如下（注意需要sdk支持解码，才能正常使用）：
 *              WAV = 0, MP3 = 1, SPEEX = 2, AAC = 3, AMR = 4, M4A = 5, PCM = 6, OPUS = 7, FLAC = 8, M3U8 = 9, M4B = 10, ULAW = 11,
 *           size：歌曲长度，单位字节数
 */
OPERATE_RET tuya_speaker_service_local_play(CHAR_T *url, CHAR_T *song_name, CHAR_T *artist, INT_T format, INT_T size);
OPERATE_RET tuya_speaker_service_local_play_with_audioId(CHAR_T *url, CHAR_T *audioId, CHAR_T *song_name, CHAR_T *artist, INT_T format, INT_T size);

BOOL_T tuya_speaker_service_player_is_local(VOID);

/** ****************************************************************************
 * @brief       : speaker service bussniss interface for tts play service
 */

OPERATE_RET tuya_speaker_service_tone_play(CONST CHAR_T *url);
OPERATE_RET tuya_speaker_service_tone_play_loop(CONST CHAR_T *url, VOID *param);
OPERATE_RET tuya_speaker_service_tone_stop(VOID);
BOOL_T      tuya_speaker_service_tone_is_playing(VOID);
BOOL_T      tuya_speaker_service_tone_type_is_alert(CHAR_T *url);
BOOL_T      tuya_speaker_service_tone_type_is_call(CHAR_T *url);
CHAR_T      *tuya_speaker_service_tone_get_callbackValue(CHAR_T *url);

OPERATE_RET tuya_speaker_service_tone_play_data(CHAR_T *id, INT_T format, CHAR_T *data, INT_T len);

/** ****************************************************************************
 * @brief       : speaker service bussniss interface for volume service
 */

OPERATE_RET tuya_speaker_service_set_volume(INT_T volume);
INT_T       tuya_speaker_service_get_volume(VOID);

/*******************************************************************************
 * new volume set/get interface
 * 使用新接口注意实事项：
 *  1.需要保证tuya_speaker_service_set_volume设置为最大值，一般默认是最大值
 *  2.当为蓝牙时，无需关注蓝牙音量同步，sdk里面会同步，和本地保持一致
 *  3.当切换成dlna播放时，需要先设置一下dlna设备音量进行同步
 *  4.当从dlna播放切成其他播放时，切换后，需要进行一次音量同步（可以是获取/也可以是设置），因为dlna音量可能被dlna设备更改
 *  5.当播放为a2dp sink时，因为音乐流不走我们的播放器，直接给到pulseaudio进行播放，a2dp的音量必须调用
      tuya_speaker_service_set_volume调节，这是一个缺陷
*******************************************************************************/
OPERATE_RET tuya_speaker_service_tone_set_volume(INT_T volume);
INT_T       tuya_speaker_service_tone_get_volume(VOID);

OPERATE_RET tuya_speaker_service_music_set_volume(INT_T volume);
INT_T       tuya_speaker_service_music_get_volume(VOID);

/** ****************************************************************************
 * @brief       : speaker service bussniss interface for dialogue session service
 */
BOOL_T      tuya_speaker_service_is_multi_round_session(VOID);
VOID tuya_speaker_service_set_multi_round_session(BOOL_T keep);

CHAR_T     *tuya_speaker_service_get_session_id(VOID);
OPERATE_RET tuya_speaker_service_set_session_id(CONST CHAR_T *session_id);

OPERATE_RET tuya_speaker_service_report_capability(TUYA_SPEAKER_SERVICE_CAPABILITY_E cap);

#ifdef __cplusplus
}
#endif

#endif /* __TUYA_SPEAKER_SERVICE_H__ */
