/*
 * @Description : audio player playlinst
 * @FilePath    : tuya_audio_playlist.h
 * @Version     : v0.0.0
 * @Company     : ClarePhang
 * @Author      : clare.phang <clare.phang@foxmail.com>
 * @Date        : 2022-06-07 17:54:12
 * @LastEditors : dingbao.peng
 * @LastEditTime: 2022-06-30 10:53:46
 */
#ifndef __TUYA_AUDIO_PLAYLIST_H__
#define __TUYA_AUDIO_PLAYLIST_H__

#ifdef __cplusplus
extern "C" {
#endif /* #ifdef __cplusplus */

#include "tuya_cloud_types.h"
#include "tuya_cloud_com_defs.h"

/**
 * @brief       : playlist audio infomation item
 * @details     : [协议文档-中文在线语音交互协议](https://wiki.tuya-inc.com:7799/page/92840194)
 */
typedef struct audio_info_item {
    INT_T   index;                          /*!< Number, index of audio list */

    /* NOTE: 协议报文类型，只关心播放相关 */
    CHAR_T *type;                           /*!< String, Packet type, likely "playTts" "playAudio"*/

    /* NOTE: 在线TTS相关字段 */
    CHAR_T *preTtsUrl;                      /*!< String, 如果有该tts url，则优先播放 */
    CHAR_T *pskPreTtsUrl;                   /*!< String, psk的 preTtsUrl */
    CHAR_T *preRequestType;                 /*!< String, get / post. 具体资源支持哪种请求方式 */
    CHAR_T *preRequestBody;                 /*!< String, only for post. 如果是post请求，这里为request body 参数 */
    INT_T   preFormat;                      /*!< String, wav / mp3 etc.. tts的语音格式，默认mp3。 / 前置tts的语音格式 */

    /* NOTE: 对话相关字段 */
    CHAR_T *messageId;                      /*!< String, 记录ID，由音箱上传音频时生成 */
    CHAR_T *sessionId;                      /*!< String, 会话ID，多轮对话场景使用，由服务端生成 */
    BOOL_T  keepSession;                    /*!< Bool, true / flase. 音箱播放完是否保存等待状态，在多轮对话中会使用到 */

    /* NOTE: 播放任务类型细分字段 */
    CHAR_T *taskId;                         /*!< String, taskId task timestamp */
    CHAR_T *taskType;                       /*!< String, normal/call/clock/alert/ring/bell.
                                                播放音频的任务类型，音乐、闹钟、提醒等，clock或alert相对特殊，设备端播放完音频就不继续请求下一首*/

    /* NOTE: 在线TTS播放云端交互字段 */
    CHAR_T *callbackValue;                  /*!< String, 回复内容 非必填, 类型为无字符串 */
    BOOL_T  callbackFlag;                   /*!< Bool， true / flase. tts播放结束后是否需要回复 非必填 */
    INT_T   playDuration;                   /*!< Number, 背景音乐使用，表示此资源需要的播放时长 */

    /* NOTE: 媒体资源播放列表相关字段 */
    INT_T   audioId;                        /*!< Number, 歌曲 记录ID */
    CHAR_T *audioUrl;                       /*!< String, 歌曲 播放url */
    CHAR_T *audioRequestType;               /*!< String, 歌曲 http获取方法get/post. 具体资源支持哪种请求方式 */
    CHAR_T *audioRequestBody;               /*!< String, 歌曲 http post body。如果是post请求，这里为request body 参数 */
    INT_T   audioFormat;                    /*!< String, 歌曲 音频的解码格式 */
    CHAR_T *audioAlbumId;                   /*!< String, 歌曲 专辑ID */
    CHAR_T *audioAudioId;                   /*!< String, 歌曲 专辑内的音频ID */
    CHAR_T *audioContentType;               /*!< String, 歌曲 音频内容类型 */
    INT_T   audioDuration;                  /*!< Number, 歌曲 音频时长，单位：秒 */
    INT_T   audioSize;                      /*!< Number, 歌曲 音频大小 */
    CHAR_T *audioSongName;                  /*!< String, 歌曲 名称 */
    CHAR_T *audioArtist;                    /*!< String, 歌曲 歌手名字 */
    CHAR_T *imgUrl;                         /*!< String, 歌曲 图片*/

    struct audio_info_item *prev, *next;    /*!< List structure pointer domain  */
} TUYA_AUDIO_INFO_ITEM_S;

typedef struct playlist_config {
    CHAR_T *name;                           /*!< Name of the playlist */
    INT_T   max_size;                       /*!< Maximum number size of items in the playlist, default is 10 */
} TUYA_PLAYLIST_CONFIG_S;

typedef struct playlist *TUYA_PLAYLIST_HANDLE;

/** ****************************************************************************
 * @brief       : Play list item operation
 *              *_item_create - create a item object instance
 *              *_item_destroy - destroy a item object instance
 *              *_item_set* - set item object member field data,
 *                              like set "song_id", "song_uri", "song_name", etc.
 * ****************************************************************************/
OPERATE_RET tuya_playlist_item_create(TUYA_AUDIO_INFO_ITEM_S **item);
OPERATE_RET tuya_playlist_item_destroy(TUYA_AUDIO_INFO_ITEM_S *item);

OPERATE_RET tuya_playlist_item_set_index(TUYA_AUDIO_INFO_ITEM_S *item, INT_T index);
OPERATE_RET tuya_playlist_item_set_type(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *type);
OPERATE_RET tuya_playlist_item_set_preTtsUrl(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *preTtsUrl);
OPERATE_RET tuya_playlist_item_set_pskPreTtsUrl(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *pskPreTtsUrl);
OPERATE_RET tuya_playlist_item_set_preRequestType(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *preRequestType);
OPERATE_RET tuya_playlist_item_set_preRequestBody(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *preRequestBody);
OPERATE_RET tuya_playlist_item_set_preFormat(TUYA_AUDIO_INFO_ITEM_S *item, INT_T preFormat);
OPERATE_RET tuya_playlist_item_set_messageId(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *messageId);
OPERATE_RET tuya_playlist_item_set_sessionId(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *sessionId);
OPERATE_RET tuya_playlist_item_set_keepSession(TUYA_AUDIO_INFO_ITEM_S *item, BOOL_T keepSession);
OPERATE_RET tuya_playlist_item_set_taskId(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *taskId);
OPERATE_RET tuya_playlist_item_set_taskType(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *taskType);
OPERATE_RET tuya_playlist_item_set_callbackValue(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *callbackValue);
OPERATE_RET tuya_playlist_item_set_callbackFlag(TUYA_AUDIO_INFO_ITEM_S *item, BOOL_T callbackFlag);
OPERATE_RET tuya_playlist_item_set_audioId(TUYA_AUDIO_INFO_ITEM_S *item, INT_T audioId);
OPERATE_RET tuya_playlist_item_set_audioUrl(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *audioUrl);
OPERATE_RET tuya_playlist_item_set_audioRequestType(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *audioRequestType);
OPERATE_RET tuya_playlist_item_set_audioRequestBody(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *audioRequestBody);
OPERATE_RET tuya_playlist_item_set_audioFormat(TUYA_AUDIO_INFO_ITEM_S *item, INT_T audioFormat);
OPERATE_RET tuya_playlist_item_set_audioAlbumId(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *audioAlbumId);
OPERATE_RET tuya_playlist_item_set_audioAudioId(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *audioAudioId);
OPERATE_RET tuya_playlist_item_set_audioContentType(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *audioContentType);
OPERATE_RET tuya_playlist_item_set_audioDuration(TUYA_AUDIO_INFO_ITEM_S *item, INT_T audioDuration);
OPERATE_RET tuya_playlist_item_set_audioSize(TUYA_AUDIO_INFO_ITEM_S *item, INT_T audioSize);
OPERATE_RET tuya_playlist_item_set_audioSongName(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *audioSongName);
OPERATE_RET tuya_playlist_item_set_audioArtist(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *audioArtist);
OPERATE_RET tuya_playlist_item_set_playDuration(TUYA_AUDIO_INFO_ITEM_S *item, INT_T duration);
OPERATE_RET tuya_playlist_item_set_imgUrl(TUYA_AUDIO_INFO_ITEM_S *item, CHAR_T *imgUrl);

/** ****************************************************************************
 * @brief       : Play list operation
 *              *_create - create a play list object
 *              *_destroy - destroy a play list object
 *              *_add - add a item to play list, modify update or add new item
 *              *_del - delete a item from play list
 *              *_get_* - get a item from play list or play list other info,
 *                          like get "current item", "previous item", "next item",
 *                          "rand item", "play list size number", etc.
 *              - 特别的：获取上下一首，需要关心播放模式，为解耦播放器播放模式关联。
 *                  此处设计为：播放列表只关心当前是否需要循环播放当前item信息，
 *                  而item如何获取由对应音源的播放器自行根据播放模式通过调用入参is_cycle调整。
 * ****************************************************************************/
OPERATE_RET tuya_playlist_create(TUYA_PLAYLIST_HANDLE *handle, TUYA_PLAYLIST_CONFIG_S *cfg);
OPERATE_RET tuya_playlist_destroy(TUYA_PLAYLIST_HANDLE handle);

OPERATE_RET tuya_playlist_add(TUYA_PLAYLIST_HANDLE handle, TUYA_AUDIO_INFO_ITEM_S *item);
OPERATE_RET tuya_playlist_del(TUYA_PLAYLIST_HANDLE handle, TUYA_AUDIO_INFO_ITEM_S *item);
OPERATE_RET tuya_playlist_clear(TUYA_PLAYLIST_HANDLE handle);

INT_T       tuya_playlist_get_size(TUYA_PLAYLIST_HANDLE handle);

OPERATE_RET tuya_playlist_get_curr(TUYA_PLAYLIST_HANDLE handle, TUYA_AUDIO_INFO_ITEM_S **item);
OPERATE_RET tuya_playlist_get_rand(TUYA_PLAYLIST_HANDLE handle, TUYA_AUDIO_INFO_ITEM_S **item);
OPERATE_RET tuya_playlist_get_prev(TUYA_PLAYLIST_HANDLE handle, BOOL_T is_cycle, TUYA_AUDIO_INFO_ITEM_S **item);
OPERATE_RET tuya_playlist_get_next(TUYA_PLAYLIST_HANDLE handle, BOOL_T is_cycle, TUYA_AUDIO_INFO_ITEM_S **item);

OPERATE_RET tuya_playlist_get_by_index(TUYA_PLAYLIST_HANDLE handle, INT_T index, TUYA_AUDIO_INFO_ITEM_S **item);
OPERATE_RET tuya_playlist_get_by_audioId(TUYA_PLAYLIST_HANDLE handle, INT_T audioId, TUYA_AUDIO_INFO_ITEM_S **item);
OPERATE_RET tuya_playlist_get_by_preTtsUrl(TUYA_PLAYLIST_HANDLE handle, CHAR_T *preTtsUrl, TUYA_AUDIO_INFO_ITEM_S **item);
OPERATE_RET tuya_playlist_get_by_audioUrl(TUYA_PLAYLIST_HANDLE handle, CHAR_T *audioUrl, TUYA_AUDIO_INFO_ITEM_S **item);

#ifdef __cplusplus
}
#endif /* #ifdef __cplusplus */

#endif /** __TUYA_AUDIO_PLAYLIST_H__ */
