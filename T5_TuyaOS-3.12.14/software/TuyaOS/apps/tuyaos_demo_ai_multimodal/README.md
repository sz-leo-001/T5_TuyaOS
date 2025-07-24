# tuyaos_demo_ai_audio

## 简介

> **说明：**
*`tuyaos_demo_ai_audio`  基于`tuyaos_demo_quickstart`并保留了该示例的全部功能。开发者可以先参考`tuyaos_demo_quickstart`示例熟悉 TuyaOS 开发流程，验证手上的模组是否能够正常联网。*

`tuyaos_demo_ai_audio`示例的目的是演示`TuyaOS Wukong AI`开发框架的基本能力，方便开发者借助此示例熟悉`TuyaOS Wukong AI`的开发流程。


## 文件介绍
|                文件                |                功能                        |
|:----------------------------------:|:-----------------------------------------:|
|      wukong/ai_audio_demo.c        | AI audio demo入口文件    |
|      wukong/ai_audio_agent.c       | 云端智能体交互，数据上行与下行的通道处理 |
|      wukong/ai_audio_input.c       | 音频输入与上传云端智能体，按键唤醒处理  |
|      wukong/ai_audio_player.c      | 缓存云端智能体下发的音频与播放       |
|      wukong/board/tkl_player.c     | 音频文件（MP3格式）的实际解码与播放   |
|      wukong/board/ai_board.c       | 模组音频输入与输出的配置参数（如有）   |
|      wukong/assets/*.c             | 系统提示音文件（包含转换工具）   |

## 示例入口

在函数`OPERATE_RET __soc_device_init(VOID_T)`增加示例入口调用，
>   /* Start AI demo */
    extern OPERATE_RET ai_audio_demo_init(VOID_T);
    ai_audio_demo_init();

## 示例介绍

![alt text](./doc/entry.png)

### ai_audio_agent_init

该函数用来初始化AI智能体客户端，建立并维护与涂鸦云端智能体之间的连接。
``` c
    // {
    //     "duration": 100,
    //     "albumName": "测试专辑",
    //     "artist": "周杰伦",
    //     "trackName": "玫瑰花的葬礼",
    //     "trackTags": [
    //         "音乐",
    //         "music",
    //         "song",
    //         "歌曲",
    //         "mp3",
    //         "许嵩"
    //     ],
    //     "class": "com.tuya.polysense.client.demo.response.TrackInfoResp",
    //     "albumCoverURL": "http://imgopen.xmcdn.com/group64/M02/08/94/wKgMc11L8M2SQ1wCAAbffih2dAI698.jpg!op_type=5&upload_type=album&device_type=ios&name=medium&magick=png",
    //     "playURL": "https://ice-public-1254153901.cos.ap-shanghai.myqcloud.com/test/m4/许嵩-玫瑰花的葬礼.mp3"
    // }
    STATIC VOID __ai_agent_parse_playlist(ty_cJSON *playItem)
    {
        ty_cJSON *duration = ty_cJSON_GetObjectItem(playItem, "duration");
        ty_cJSON *albumName = ty_cJSON_GetObjectItem(playItem, "albumName");
        ty_cJSON *artist = ty_cJSON_GetObjectItem(playItem, "artist");
        ty_cJSON *trackName = ty_cJSON_GetObjectItem(playItem, "trackName");
        ty_cJSON *trackTags = ty_cJSON_GetObjectItem(playItem, "trackTags");
        ty_cJSON *class = ty_cJSON_GetObjectItem(playItem, "class");
        ty_cJSON *albumCoverURL = ty_cJSON_GetObjectItem(playItem, "albumCoverURL");
        ty_cJSON *playURL = ty_cJSON_GetObjectItem(playItem, "playURL");
        // TODO
    }

    // {"bizId":"asr-1741763201372","bizType":"ASR","eof":1,"data":{"text":"这是ASR文本！"}}
    // {"bizId":"nlg-1741763173046","bizType":"NLG","eof":0,"data":{"content":"这是NLG响应文本！","appendMode":"append","finish":false}}
    // {"bizId":"skill-........emo","bizType":"SKILL","eof":1,"data":{"code":"emo","skillContent":{"emotion": ["sad", "happy"], "text":["😢","😀"]}}}
    // {"bizId":"skill-......music","bizType":"SKILL","eof":1,"data":{"code":"music","skillContent":{"playList": [item1, item2]}}}
    STATIC VOID __ai_agent_txt_cb(ty_cJSON *root)
    {
        INT_T i = 0;
        ty_cJSON *bizType = ty_cJSON_GetObjectItem(root, "bizType");
        ty_cJSON *eof = ty_cJSON_GetObjectItem(root, "eof");
        ty_cJSON *data = ty_cJSON_GetObjectItem(root, "data");

        if (eof->valueint && (strcmp(bizType->valuestring, "ASR") == 0)) {
            ty_cJSON *text = ty_cJSON_GetObjectItem(data, "text");
            PR_DEBUG("ASR text: %s", text->valuestring);
            // TODO
        } else if (strcmp(bizType->valuestring, "NLG") == 0) {
            ty_cJSON *content = ty_cJSON_GetObjectItem(data, "content");
            PR_DEBUG("NLG text: %s", content->valuestring);
            // TODO
        } else if (eof->valueint && strcmp(bizType->valuestring, "SKILL") == 0) {
            ty_cJSON *code = ty_cJSON_GetObjectItem(data, "code");
            ty_cJSON *skillContent = ty_cJSON_GetObjectItem(data, "skillContent");
            PR_DEBUG("skill code: %s", code->valuestring);
            PR_DEBUG("skill content: %s", skillContent->valuestring);

            // TODO
            if(strcmp(code->valuestring, "emo") == 0) {
                ty_cJSON *emotion = ty_cJSON_GetObjectItem(skillContent, "emotion");
                ty_cJSON *text = ty_cJSON_GetObjectItem(skillContent, "text");
                for(i = 0; i < ty_cJSON_GetArraySize(emotion); i++) {
                    PR_DEBUG("emotion: %s, text:%s", ty_cJSON_GetArrayItem(emotion, i)->valuestring, ty_cJSON_GetArrayItem(text, i)->valuestring);
                }
            } else if(strcmp(code->valuestring, "music") == 0) {
                ty_cJSON *playList = ty_cJSON_GetObjectItem(skillContent, "playList");
                for(i = 0; i < ty_cJSON_GetArraySize(playList); i++) {
                    __ai_agent_parse_playlist(ty_cJSON_GetArrayItem(playList, i));
                }
            }
        }
    }

    STATIC VOID __ai_agent_audio_cb(AI_STREAM_TYPE type, UINT8_T *data, UINT_T len)
    {
        if (type == AI_STREAM_START) {
            // start
        } else if (type == AI_STREAM_ING) {
            // data and len
        } else if (type == AI_STREAM_END) {
            // end
        }
    }

    AI_AGENT_CFG_T ai_agent_cfg = {
        .biz_code = TY_BIZCODE_AI_CHAT,
        .ai_text_cb = __ai_agent_txt_cb, // AI 文本处理（ASR，NLG，SKILL等），详见示例
        // .ai_audio_cb = __ai_agent_audio_cb, // AI 音频处理，示例内部会默认处理音频的播放，开发者如需自己处理，则打开该注释
    };

    TUYA_CALL_ERR_RETURN(ai_audio_agent_init(&ai_agent_cfg));
```

示例内部默认会处理音频与文本相关功能，开发者如需自行处理，可以注册对应的回调函数`ai_text_cb`和`ai_audio_cb`。

### ai_audio_input_init

该函数用来初始化音频输入与按键处理模块。
开发者需要指定触发按键的GPIO引脚编号`ai_trigger_pin`，以及AI交互模式（当前仅支持`按键对话`模式）。

```c
    AUDIO_INPUT_CFG_T ai_input_cfg = {
        .ai_trigger_mode = AI_TRIGGER_MODE_HOLD,
        .ai_trigger_pin = TUYA_GPIO_NUM_12,
        .spk_en_pin = TUYA_GPIO_NUM_28,
    };

    TUYA_CALL_ERR_RETURN(ai_audio_input_init(&ai_input_cfg));
```
> **注意**
> 该函数内部会创建一个线程，负责按键处理、音频输入与上传云端智能体。


### ai_audio_player_init

该函数用来初始化播放器模块。

```c
    AUDIO_PLAYER_CFG_T ai_player_cfg = {
        .rsvd = 0,
    };

    TUYA_CALL_ERR_RETURN(ai_audio_player_init(&ai_player_cfg));
```
> **注意**
> 该函数内部会创建一个线程，负责解码与播放云端智能体下发的音频文件。

## 定制系统提示音

本示例当前使用的系统提示音包括如下（默认中文）：
- 配网提示音
- 联网提示音
- 断网提示音
- ASR识别失败提示音

开发者可以自定义相应的提示音，具体步骤如下：
```python
1. 准备好提示音文件（中英文，MP3格式），命名请参考示例的音频文件
2. 进入assets目录，将提示音文件拷贝入media文件夹
3. 执行转换脚本: python ./scripts/gen_media_src.py ./media
4. 转换成功，则相应的头文件与源文件会自动更新
5. 编译与生成固件，验证提示音效果
```

## AI交互模式

本示例支持4种AI交互模式，详见`ai_audio_input.h`。

- **按键对话**：长按按键开始对话，按键松开结束对话
- **按键唤醒-回合对话**：唤醒后/播报完成随时开始新的对话
- **语音唤醒-回合对话**：唤醒后/播报完成随时开始新的对话
- **随意对话**：需先按键唤醒或者语音唤醒。唤醒后/播报时可随时打断当前对话，开始新的对话

初始化`ai_audio_input_init`时指定AI交互模式，默认**按键对话**。

除**按键对话**模式外，其他几种交互模式，需要支持VAD/ASR等能力。开发者还需配置超时时间（无语音对话），默认30s。超时后需要再次唤醒才能重新进入对话模式。

这里为了方便理解，以 **随意对话** 为例提供了一个简单的流程图：

![alt text](https://images.tuyacn.com/rms-static/e9f229f0-4db0-11f0-9f57-5d628208d2a7-1750408268303.svg?tyName=tuyaos_demo_ai_multimodal_free_mode.svg)

## 设备重置
快速上下电3次即可重置设备。

## 驱动适配
本示例需要使用开发环境提供的音频采集与输出能力，详细请参考`tkl_audio.h`。

## 支持与帮助

在开发过程遇到问题，您可以登录 [TuyaOS 开发者论坛](https://www.tuyaos.com/viewforum.php?f=2) 发帖进行沟通咨询。

## 更多资料

[**TuyaOS 开发者文档中心**](https://developer.tuya.com/cn/docs/iot-device-dev/TuyaOS-course?id=Kbxa3zfh6ovn8)
