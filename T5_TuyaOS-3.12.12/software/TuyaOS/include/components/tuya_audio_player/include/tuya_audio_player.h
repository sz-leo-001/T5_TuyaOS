/**
 * @file tuya_audio_player.h
 * @author baijue.huang@tuya.com
 * @brief tuya audio player
 * @version 0.1
 * @date 2022-5-31
 * 
 * @copyright Copyright (c) 2022
 * 
 */

#ifndef __TUYA_AUDIO_PLAYER_H__
#define __TUYA_AUDIO_PLAYER_H__

/***********************************************************************
 ** INCLUDE                                                           **
 **********************************************************************/
#include "tuya_cloud_types.h"
#include "tuya_cloud_com_defs.h"

#ifdef __cplusplus
extern "C" {
#endif

/***********************************************************************
 ** CONSTANT ( MACRO AND ENUM )                                       **
 **********************************************************************/

typedef enum
{
    TUYA_AUDIO_PLAYER_TYPE_INVALID = -1,
    TUYA_AUDIO_PLAYER_TYPE_MUSIC = 0,
    TUYA_AUDIO_PLAYER_TYPE_TONE,
    TUYA_AUDIO_PLAYER_TYPE_VOIP,
    TUYA_AUDIO_PLAYER_TYPE_BGM,
    TUYA_AUDIO_PLAYER_TYPE_END
} TUYA_AUDIO_PLAYER_TYPE_E;

/**
 * @brief Audio player event enumeration.
 */
typedef enum player_event {
    TUYA_PLAYER_EVENT_IDLE          = 0,        /*!< Event play idle */
    TUYA_PLAYER_EVENT_POSITION      = 1,
    TUYA_PLAYER_EVENT_STARTED       = 2,        /*!< Event play start success */
    TUYA_PLAYER_EVENT_PAUSED        = 3,        /*!< Event play pause success */
    TUYA_PLAYER_EVENT_RESUMED       = 4,        /*!< Event play resume success */
    TUYA_PLAYER_EVENT_STOPPED       = 5,        /*!< Event play stop success */
    TUYA_PLAYER_EVENT_FINISHED      = 6,        /*!< Event play finish success */

    TUYA_PLAYER_EVENT_STREAM_ERROR  = 7,        /*!< Event play stream process error */
    TUYA_PLAYER_EVENT_DECODE_ERROR  = 8,        /*!< Event play decode process error */
    TUYA_PLAYER_EVENT_DEVICE_ERROR  = 9,        /*!< Event play playback device error */
    TUYA_PLAYER_EVENT_PLAYLIST_ERROR= 10,        /*!< Event play playlist error */
    TUYA_PLAYER_EVENT_UNKNOWN_ERROR = 11,       /*!< Event play unknown error */
} TUYA_PLAYER_EVENT_E;

/**
 * @brief Audio player state enumeration.
 */
typedef enum player_state {
    TUYA_PLAYER_STATE_IDLE      = TUYA_PLAYER_EVENT_IDLE,       /*!< State idle */
    TUYA_PLAYER_STATE_PLAYING   = TUYA_PLAYER_EVENT_STARTED,    /*!< State playing */
    TUYA_PLAYER_STATE_PAUSED    = TUYA_PLAYER_EVENT_PAUSED,     /*!< State pause */
    TUYA_PLAYER_STATE_STOPPED   = TUYA_PLAYER_EVENT_STOPPED,    /*!< State stop */
    TUYA_PLAYER_STATE_FINISHED  = TUYA_PLAYER_EVENT_FINISHED,   /*!< State finish */

    TUYA_PLAYER_STATE_ERROR,                                    /*!< State play process error */
} TUYA_PLAYER_STATE_E;

typedef enum device_backend {
    TUYA_DEVICE_BACKEND_LOCAL,
    TUYA_DEVICE_BACKEND_A2DP_SOURCE,
} TUYA_DEVICE_BACKEND_E;

typedef enum device_backend_EVT {
    TUYA_DEVICE_BACKEND_EVT_START,
    TUYA_DEVICE_BACKEND_EVT_STOP,
    TUYA_DEVICE_BACKEND_EVT_DEV_CHANGE,
} TUYA_DEVICE_BACKEND_EVT_E;

typedef VOID (*DEVICE_BACKEND_CB)(TUYA_DEVICE_BACKEND_EVT_E event, VOID *data);

/***********************************************************************
 ** STRUCT                                                            **
 **********************************************************************/

/**
 * @brief audio player play extra parameters.
 * @note Not necessary!
 */
typedef struct play_extra_para {
    INT_T   format;                             /*!< The play extra parameter. Format, likely "mp3" "wav" "flac" etc.
                                                 * 预留对播放 url 不包含音频编码类型，但是解码器集合又无法自动探测解码类型使用。 */
    CHAR_T *method;                             /*!< The play extra parameter. Stream method string, likely "http" "https" "ws" "wss" "file" etc.
                                                 * 预留对播放 url 无法知道具体使用使用何种拉流方法标注。
                                                 * 非必须，且为了方便解耦，以字符串作为标注格式 */
    CHAR_T *post_body;                          /*!< The play extra parameter. Stream method http post body string, SPEC for "http" "https" post.
                                                 * 非必须，特别应对为http.post拉流方法时，需要提供post body. 该字段非空则判断为使用http.post, 缺省则为http.get */
    BOOL_T  delay_play;                         /*!< The play extra parameter.不需要立马播放的，可以将该标识位设置为TRUE，通过调用tuya_audio_player_resume开始播放*/
    BOOL_T  loop_play;                          /*!< The play extra parameter.循环播放*/
} TUYA_PLAY_EXTRA_PARA_S;

/**
 * @brief audio player event callback function infomation
 */
typedef struct player_event_info {
    TUYA_AUDIO_PLAYER_TYPE_E    src;            /*!< Audio source */
    CHAR_T                     *url;            /*!< Audio URL */
    TUYA_PLAYER_EVENT_E         event;          /*!< Event event enum */
    VOID                       *data;           /*!< Event data */
    INT_T                       dlen;           /*!< Event data length */
} TUYA_PLAYER_EVENT_INFO_S;

typedef OPERATE_RET (*PLAYER_EVENT_CB) (TUYA_PLAYER_EVENT_INFO_S *info, VOID *user_data);
typedef OPERATE_RET (*PLAYER_PROGRESS_CB) (INT64_T durations, INT64_T progress);

/**
 * @brief audio player configuration parameters
 */
typedef struct audio_player_config {
    PLAYER_EVENT_CB             event_cb;       /*!< Event callback */
    VOID                       *user_data;      /*!< User data context */
} TUYA_AUDIO_PLAYER_CONFIG_S;

typedef struct player_ops_para {
    INT64_T                     pos;            /*!< Byte Position */
    INT_T                       format;         /*!< Format, likely "mp3" "wav" "flac" etc. */
    CHAR_T                     *uri;            /*!< URI */
    CHAR_T                     *method;         /*!< Stream method string, likely "http" "wss" "file" etc. */
    CHAR_T                     *post_body;      /*!< Stream method http post body string, SPEC for http post */

    BOOL_T                      delay_play;
    BOOL_T                      loop_play;
    VOID                       *user_data;      /*!< User data context */
} TUYA_PLAYER_OPS_PARA_S;

typedef struct tuya_player_device
{
    CHAR_T                      device_name[32];
    TUYA_PLAYER_OPS_PARA_S      para;

    OPERATE_RET (*play)(struct tuya_player_device *device);
    OPERATE_RET (*stop)(struct tuya_player_device *device);
    
    OPERATE_RET (*pause)(struct tuya_player_device *device, INT_T pause_flag);
    OPERATE_RET (*resume)(struct tuya_player_device *device, INT_T resume_flag);
    
    OPERATE_RET (*prev)(struct tuya_player_device *device, INT_T flag);
    OPERATE_RET (*next)(struct tuya_player_device *device, INT_T flag);
    
    OPERATE_RET (*seek)(struct tuya_player_device *device, INT64_T offset);

    OPERATE_RET (*event_notify)(TUYA_PLAYER_EVENT_INFO_S *event);                 //如果未赋值，则由内部赋值

    INT64_T     (*get_duration)(struct tuya_player_device *device);
    INT64_T     (*get_position)(struct tuya_player_device *device);

    INT_T       (*get_pause_flag)(struct tuya_player_device *device);
    TUYA_PLAYER_STATE_E (*get_status)(struct tuya_player_device *device);

    INT_T       (*write_data)(struct tuya_player_device *device, CHAR_T *buf, INT_T len, INT_T ch, INT_T rate, INT_T bits);

    OPERATE_RET (*select_backend)(struct tuya_player_device *device, TUYA_DEVICE_BACKEND_E backend, CHAR_T *device_name, DEVICE_BACKEND_CB backend_cb);

    INT_T       (*get_volume)(struct tuya_player_device *device);
    OPERATE_RET (*set_volume)(struct tuya_player_device *device, INT_T vol);

}TUYA_PLAYER_DEVICE_S;

/***********************************************************************
 ** VARIABLE                                                          **
 **********************************************************************/

/***********************************************************************
 ** FUNCTON                                                           **
 **********************************************************************/

/***********************************************************************
 * @brief       : Init audio player
 * @param[in]   : cfg - audio player config
 * @return      : OPERATE_RET
 ************************************************************************/
OPERATE_RET tuya_audio_player_init(CONST TUYA_AUDIO_PLAYER_CONFIG_S *cfg);

/***********************************************************************
 * @brief       : Deinit audio player
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_deinit(VOID);

/***********************************************************************
 * @brief       : Set play event callback
 * @param[in]   : cb - play event callback pointer
 * @param[in]   : user_data - user context
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_set_event_callback(PLAYER_EVENT_CB cb, VOID *user_data);

/***********************************************************************
 * @brief       : Notify play event infomation
 * @param[in]   : event - play event infomation pointer
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_event_notify(TUYA_PLAYER_EVENT_INFO_S *event);

/***********************************************************************
 * @brief       : register audio devicee
 * @param[in]   : player - audio player type
 * @param[in]   : device - the audio deivce
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_device_register(TUYA_AUDIO_PLAYER_TYPE_E player, TUYA_PLAYER_DEVICE_S *device);

/***********************************************************************
 * @brief       : unregister audio devicee
 * @param[in]   : player - audio player type
 * @param[in]   : device - the audio deivce
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_device_unregister(TUYA_AUDIO_PLAYER_TYPE_E player, CHAR_T *device_name);

/***********************************************************************
 * @brief       : change audio device
 * @param[in]   : player - audio player play type
 * @param[in]   : device_name - audio player device
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_device_change(TUYA_AUDIO_PLAYER_TYPE_E player, CHAR_T *device_name);

/***********************************************************************
 * @brief       : select device backend
 * @param[in]   : backend - audio player device backend
 * @param[in]   : device_name - audio player device
 * @param[in]   : start - 启动回调
 * @param[in]   : stop - 停止回调
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_select_backend(TUYA_AUDIO_PLAYER_TYPE_E player, TUYA_DEVICE_BACKEND_E backend, CHAR_T *device_name, DEVICE_BACKEND_CB backend_cb);

/***********************************************************************
 * @brief       : Get audio player device name
 * @param[in]  : player - audio player play type
 * @return      : device
 ***********************************************************************/
CHAR_T *tuya_audio_player_get_current_device_name(TUYA_AUDIO_PLAYER_TYPE_E player);
TUYA_PLAYER_DEVICE_S *tuya_audio_player_get_current_device(TUYA_AUDIO_PLAYER_TYPE_E player);

/***********************************************************************
 * @brief       : 设置播放进度callback函数, 目前只有使用ffmpeg播放器才支持
 * @param[in]  : player - audio player play type
 * @param[in]  : progress_cb - progress cb
 * @return      : device
 ***********************************************************************/
OPERATE_RET tuya_audio_player_set_progress_cb(TUYA_AUDIO_PLAYER_TYPE_E player, PLAYER_PROGRESS_CB progress_cb);

/***********************************************************************
 * @brief       : Play the audio source
 * @param[in]   : player - audio type
 * @param[in]   : uri - audio source uri, likely uri or path etc.
 * @note        : uri 将设置给stream element，stream element将根据 uri 的类型，自动拉流。
 *                uri 格式参考如下，如果 uri 不符合 uri 格式则默认按文件路径处理(可以是绝对路径或相对路径)：
 *                  - "https://dl.xxx/audio/mp3_music.mp3"
 *                  - "http://media-ice.musicradio.com/ClassicFMMP3"
 *                  - "file://sdcard/test.mp3"
 *                  - "iis://16000:2@from.pcm/rec.wav#file"
 *                  - "iis://16000:1@record.pcm/record.wav#raw"
 *                  - "aadp://44100:2@bt/sink/stream.pcm"
 *                  - "hfp://8000:1@bt/hfp/stream.pcm"
 *                  - "https://dl.xxx/audio/tts#body#xxxx"
 *                  - "ws://tuyacn.stream.gw.xxxx"
 *                  - "wss://tuyacn.stream.gw.xxxx"
 * @param[in]   : pos - audio player position, if > 0 intended to seek to the position.
 * @param[in]   : extra - audio player play extra parameters, No special designated NULL.
 * @note        : extra 非必须，应对的是如下两种情况：
 *                  - 1. 播放连接中无编码格式，需要传入解码类型。(TODO: http content-type 动态解析 / 解码器自动探测解码类型)
 *                  - 2. 播放连接中无拉流方式，需要传入拉流方式。(FIXME: 特别应对的是: http post / ws / wss)
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_play(TUYA_AUDIO_PLAYER_TYPE_E player, CONST CHAR_T *uri, INT64_T pos, TUYA_PLAY_EXTRA_PARA_S *extra);

/***********************************************************************
 * @brief       : Pause the current audio player
 * @param[in]   : player - audio player type
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_pause(TUYA_AUDIO_PLAYER_TYPE_E player, INT_T pause_flag);

/***********************************************************************
 * @brief       : Resume the current audio player
 * @param[in]   : player - audio player type
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_resume(TUYA_AUDIO_PLAYER_TYPE_E player, INT_T resume_flag);

/***********************************************************************
 * @brief       : Stop the current audio player
 * @param[in]   : player - audio player type
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_stop(TUYA_AUDIO_PLAYER_TYPE_E player);

/***********************************************************************
 * @brief       : Seek the current audio player
 * @param[in]   : player - audio player type
 * @param[in]   : offset - offset to seek
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_seek(TUYA_AUDIO_PLAYER_TYPE_E player, INT64_T offset);

/***********************************************************************
 * @brief       : Play the next song
 * @param[in]   : player - audio player type
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_prev(TUYA_AUDIO_PLAYER_TYPE_E player);

/***********************************************************************
 * @brief       : Play the prev song
 * @param[in]   : player - audio player type
 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_next(TUYA_AUDIO_PLAYER_TYPE_E player);

/***********************************************************************
 * @brief       : Get the duration of playing music.
 * @param[in]   : player - audio player type
 * @return      : audio playing duration. Less than 0 means error. unit: ms.
 ***********************************************************************/
INT64_T     tuya_audio_player_get_duration(TUYA_AUDIO_PLAYER_TYPE_E player);

/***********************************************************************
 * @brief       : Get the postion of playing music.
 * @param[in]   : player - audio player type
 * @return      : audio playing position. Less than 0 means error. unit: ms.
 ***********************************************************************/
INT64_T     tuya_audio_player_get_position(TUYA_AUDIO_PLAYER_TYPE_E player);

/***********************************************************************
 * @brief       : Get current audio player status
 * @param[in]   : player - audio player type
 * @return      : current audio player status pointer
 ***********************************************************************/
TUYA_PLAYER_STATE_E tuya_audio_player_get_status(TUYA_AUDIO_PLAYER_TYPE_E player);

/***********************************************************************
 * @brief       : Get current audio player pause flag
 * @param[in]   : player - audio player type
 * @return      : current audio player status pointer
 ***********************************************************************/
INT_T tuya_audio_player_get_pause_flag(TUYA_AUDIO_PLAYER_TYPE_E player);

/***********************************************************************
 * @brief       : for voip write data
 * @param[in]   : player - audio player type
 * @param[in]   : buf - the audio pcm data
 * @param[in]   : len - the audio pcm data length
 * @param[in]   : ch - the audio data channels number
 * @param[in]   : rate - the audio data sample rate
 * @param[in]   : bit - the audio data bits
 * @return      : write len
 ***********************************************************************/
INT_T tuya_audio_player_write_data(TUYA_AUDIO_PLAYER_TYPE_E player, CHAR_T *buf, INT_T len, INT_T ch, INT_T rate, INT_T bits);


/***********************************************************************
 * @brief       : for get stream volume
 * @param[in]   : player - audio player type
 * @return      : the stream current volume
 ***********************************************************************/
INT_T tuya_audio_player_get_volume(TUYA_AUDIO_PLAYER_TYPE_E player);

/***********************************************************************
 * @brief       : for stream set volume
 * @param[in]   : player - audio player type
 * @param[in]   : vol - the volume to set

 * @return      : OPERATE_RET
 ***********************************************************************/
OPERATE_RET tuya_audio_player_set_volume(TUYA_AUDIO_PLAYER_TYPE_E player, INT_T vol);



#ifdef __cplusplus
}
#endif

#endif /* __TUYA_AUDIO_PLAYER_H__ */
