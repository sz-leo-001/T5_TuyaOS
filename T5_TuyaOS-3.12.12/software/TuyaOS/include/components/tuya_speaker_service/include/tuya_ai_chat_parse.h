#ifndef __TUYA_AI_CHAT_PARSE_H__
#define __TUYA_AI_CHAT_PARSE_H__

#include "tuya_cloud_types.h"
#include "tuya_cloud_com_defs.h"
#include "tuya_ai_chat_protocol.h"
#include "ty_cJSON.h"
#include "smart_frame.h"

#ifdef __cplusplus
extern "C" {
#endif

OPERATE_RET tuya_ai_chat_parse_emo(ty_cJSON *json, TUYA_AI_CHAT_EMO_T **emo);

VOID tuya_ai_chat_parse_emo_free(TUYA_AI_CHAT_EMO_T *emo);

OPERATE_RET tuya_ai_chat_parse_music(ty_cJSON *json, TUYA_AI_CHAT_MUSIC_T **media);

VOID tuya_ai_chat_parse_music_free(TUYA_AI_CHAT_MUSIC_T *media);

VOID tuya_ai_chat_parse_music_dump(TUYA_AI_CHAT_MUSIC_T *music);

OPERATE_RET tuya_ai_chat_parse_playcontrol(ty_cJSON *json, TUYA_AI_CHAT_MUSIC_T **music);

OPERATE_RET tuya_ai_chat_parse_devicecontrol(ty_cJSON *json, ty_cJSON **dp_json);

#ifdef __cplusplus
}
#endif

#endif  /* __TUYA_AI_CHAT_PARSE_H__ */
