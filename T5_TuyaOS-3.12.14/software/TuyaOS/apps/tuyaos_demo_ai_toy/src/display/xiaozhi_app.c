#include "tuya_cloud_types.h"
#include "tuya_device_cfg.h"
#include "lvgl.h"
#include "tuya_ai_display.h"
#include "string.h"
#include "font_awesome_symbols.h"

LV_FONT_DECLARE(FONT_SY_20);
LV_FONT_DECLARE(puhui_3bp_18);
LV_FONT_DECLARE(font_awesome_16_4);
LV_FONT_DECLARE(font_awesome_30_4);

typedef struct  {
    const lv_font_t *text_font;
    const lv_font_t *icon_font;
    const lv_font_t *emoji_font;
} DisplayFonts;

// typedef enum {
//     TY_STATUS_PROVISIONING = 0,
//     TY_STATUS_INITIALIZING,
//     TY_STATUS_LISTENING,
//     TY_STATUS_SPEAKING,
//     TY_STATUS_STANDBY,
// };

// const char* ENTERING_WIFI_CONFIG_MODE = "配网中...";
// const char* ENTERING_WIFI_CONFIG_MODE_EN = "Provisioning";
// const char* INITIALIZING = "初始化...";
// const char* INITIALIZING_EN = "Initializing";
// const char* LISTENING = "聆听中...";
// const char* LISTENING_EN = "Listening";
// const char* SPEAKING = "说话中...";
// const char* SPEAKING_EN = "Speaking";
// const char* STANDBY = "待命";
// const char* STANDBY_EN = "Waiting";
static const char* chat_mode_str[] = {
    "长按", "LongPress",
    "按键", "ShortPress",
    "唤醒", "Keyword",
    "随意", "Free",
};

#define PROVISIONING    chat_status_str[0  + lang]
#define INITIALIZING    chat_status_str[2  + lang]
#define STANDBY         chat_status_str[6  + lang]
#define LISTENING       chat_status_str[8  + lang]
#define UPLOADING       chat_status_str[10 + lang]
#define THINKING        chat_status_str[12 + lang]
#define SPEAKING        chat_status_str[14 + lang]


static const char* chat_status_str[] = {
    "配网中...",    "Provisioning",
    "初始化...",    "Initializing",
    "连接中...",    "Connecting",
    "待命",         "Waiting",
    "聆听中...",    "Listening",
    "上传中...",    "Uploading",
    "思考中...",    "Thinking",
    "说话中...",    "Speaking",
};

static uint8_t lang = TY_AI_DEFAULT_LANG;
static uint8_t mode = TY_AI_DEFAULT_CHAT_MODE;
static uint8_t status;
static DisplayFonts  fonts_;
static  lv_obj_t    *status_bar_ ;
static  lv_obj_t    *content_;
static  lv_obj_t    *container_;
static  lv_obj_t    *side_bar_;
static  lv_obj_t    *emotion_label_;
static  lv_obj_t    *battery_label_;
static  lv_obj_t    *chat_message_label_;
static  lv_obj_t    *network_label_;
static  lv_obj_t    *notification_label_;
static  lv_obj_t    *status_label_;
static  lv_obj_t    *mute_label_;

typedef struct  {
    const lv_font_t *text_font;
    const lv_font_t *icon_font;
    const lv_font_t *emoji_font;
} DisplayFonts_t;

const lv_font_t* font_emoji_64_init(void);

void tuya_xiaozhi_init(void)
{
    fonts_.text_font = &puhui_3bp_18; 
    fonts_.icon_font = &font_awesome_16_4; 
    fonts_.emoji_font = font_emoji_64_init(); 

    lv_obj_t *screen = lv_scr_act();
    lv_obj_set_style_text_font(screen, fonts_.text_font, 0);
    lv_obj_set_style_text_color(screen, lv_color_black(), 0);

    /* Container */
    container_ = lv_obj_create(screen);
    lv_obj_set_size(container_, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_flex_flow(container_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(container_, 0, 0);
    lv_obj_set_style_border_width(container_, 0, 0);
    lv_obj_set_style_pad_row(container_, 0, 0);

    /* Status bar */
    status_bar_ = lv_obj_create(container_);
    lv_obj_set_size(status_bar_, LV_HOR_RES, fonts_.text_font->line_height);
    lv_obj_set_style_radius(status_bar_, 0, 0);
    
    /* Content */
    content_ = lv_obj_create(container_);
    lv_obj_set_scrollbar_mode(content_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_radius(content_, 0, 0);
    lv_obj_set_width(content_, LV_HOR_RES);
    lv_obj_set_flex_grow(content_, 1);


    lv_obj_set_flex_flow(content_, LV_FLEX_FLOW_COLUMN); // 垂直布局（从上到下）
    lv_obj_set_flex_align(content_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_SPACE_EVENLY); // 子对象居中对齐，等距分布

    emotion_label_ = lv_label_create(content_);
    lv_obj_set_style_text_font(emotion_label_, fonts_.emoji_font, 0);
    lv_label_set_text(emotion_label_, "😶");

    chat_message_label_ = lv_label_create(content_);
    lv_label_set_text(chat_message_label_, "");
    lv_obj_set_width(chat_message_label_, LV_HOR_RES * 0.9); // 限制宽度为屏幕宽度的 90%
    lv_label_set_long_mode(chat_message_label_, LV_LABEL_LONG_WRAP); // 设置为自动换行模式
    lv_obj_set_style_text_align(chat_message_label_, LV_TEXT_ALIGN_CENTER, 0); // 设置文本居中对齐

    /* Status bar */
    lv_obj_set_flex_flow(status_bar_, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(status_bar_, 0, 0);
    lv_obj_set_style_border_width(status_bar_, 0, 0);
    lv_obj_set_style_pad_column(status_bar_, 0, 0);
    lv_obj_set_style_pad_left(status_bar_, 2, 0);
    lv_obj_set_style_pad_right(status_bar_, 2, 0);

    // CHAR_T ccode[COUNTRY_CODE_LEN] = {0};
    // OPERATE_RET ret = tal_wifi_get_country_code(ccode);
    // UINT8_T lang = (ret == OPRT_OK) ? (NULL != strstr(ccode, "CN")? 0 : 1):TY_AI_DEFAULT_LANG;

    notification_label_ = lv_label_create(status_bar_);
    // lv_obj_set_flex_grow(notification_label_, 1);
    lv_obj_set_style_text_align(notification_label_, LV_TEXT_ALIGN_LEFT, 0);
    lv_label_set_text(notification_label_, chat_mode_str[mode * 2 + lang]);
    // lv_obj_add_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);

    status = 0;
    status_label_ = lv_label_create(status_bar_);
    lv_obj_set_flex_grow(status_label_, 1);
    lv_label_set_long_mode(status_label_, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(status_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(status_label_, INITIALIZING);

    network_label_ = lv_label_create(status_bar_);
    lv_obj_set_style_text_font(network_label_, fonts_.icon_font, 0);
    lv_label_set_text(network_label_, FONT_AWESOME_WIFI_OFF);
    
    battery_label_ = lv_label_create(status_bar_);
    lv_label_set_text(battery_label_, FONT_AWESOME_BATTERY_FULL);
    lv_obj_set_style_text_font(battery_label_, fonts_.icon_font, 0);

    mute_label_ = lv_label_create(status_bar_);
    lv_obj_set_style_text_font(mute_label_, fonts_.icon_font, 0);
    lv_label_set_text(mute_label_, FONT_AWESOME_VOLUME_MEDIUM);
}


void SetEmotion(const char* emotion) 
{
    struct Emotion {
        const char* icon;
        const char* text;
    };

    static const struct Emotion emotions[] = {
        {"😶", "neutral"},
        {"🙂", "happy"},
        {"😆", "laughing"},
        {"😂", "funny"},
        {"😔", "sad"},
        {"😠", "angry"},
        {"😭", "crying"},
        {"😍", "loving"},
        {"😳", "embarrassed"},
        {"😯", "surprise"},
        {"😱", "shocked"},
        {"🤔", "thinking"},
        {"😉", "winking"},
        {"😎", "cool"},
        {"😌", "relaxed"},
        {"🤤", "delicious"},
        {"😘", "kissy"},
        {"😏", "confident"},
        {"😴", "sleepy"},
        {"😜", "silly"},
        {"🙄", "confused"}
    };
    

    int i = 0;
    struct Emotion *it = NULL; 

    // 查找匹配的表情
    for (i  = 0; i < sizeof(emotions) / sizeof(struct Emotion); i++) {
        if (0 == strcasecmp(emotions[i].text,  emotion)) {
            it = &emotions[i];
            break;
        }
    }

    // 如果找到匹配的表情就显示对应图标，否则显示默认的neutral表情
    lv_obj_set_style_text_font(emotion_label_, fonts_.emoji_font, 0);
    if (it) {
        lv_label_set_text(emotion_label_, it->icon);
    } else {
        lv_label_set_text(emotion_label_, "😶");
    }
}


void SetChatMessage(const char* role, const char* content) {
    if (chat_message_label_ == NULL) {
        return;
    }
    lv_label_set_text(chat_message_label_, content);
}


void SetStatus(const char* status) {
    if (status_label_ == NULL) {
        return;
    }
    bk_printf("set status %s\n", status);
    lv_label_set_text(status_label_, status);
}

#define MAX_LEN_DISPLAY_ONE_TIME 200
void SetDynamicMessage(int is_ai, const char *data, int len) 
{
    if (chat_message_label_ == NULL) {
        return;
    }

    static char  ai_text_window[MAX_LEN_DISPLAY_ONE_TIME + 1];
    static int   ai_text_window_len = 0;
    static int   cur_is_ai = 0;
    
    if (cur_is_ai != is_ai) {
        memset(ai_text_window, 0, MAX_LEN_DISPLAY_ONE_TIME+  1);
        ai_text_window_len = 0;
        cur_is_ai = is_ai;
    }

    int tmp_len = len;
    while (tmp_len > 0) {
        // reset window
        if (ai_text_window_len >= MAX_LEN_DISPLAY_ONE_TIME) {
            memset(ai_text_window, 0, MAX_LEN_DISPLAY_ONE_TIME+  1);
            ai_text_window_len = 0;
        }

        int cp_len = (tmp_len > (MAX_LEN_DISPLAY_ONE_TIME - ai_text_window_len))? (MAX_LEN_DISPLAY_ONE_TIME-ai_text_window_len):tmp_len;
        memcpy(ai_text_window+ai_text_window_len, data+len-tmp_len, cp_len);
        ai_text_window_len += cp_len;
        tmp_len -= cp_len;
        // bk_printf("%s\n", ai_text_window);

        lv_label_set_text(chat_message_label_, ai_text_window);
    }
}

void tuya_xiaozhi_app(TY_DISPLAY_MSG_T *msg)
{   
    switch (msg->type) {
    case TY_DISPLAY_TP_LANGUAGE:
        bk_printf("recv language %d\n", msg->data[0]);
        if (msg->data[0] != lang) {
            lang = msg->data[0]; 
            bk_printf("language change to %d, update status to %s, mode to %s\n", lang, chat_status_str[status * 2 + lang], chat_mode_str[mode * 2 + lang]);
            SetStatus(INITIALIZING);    
            lv_label_set_text(notification_label_, chat_mode_str[mode * 2 + lang]);
        }
        break;
    case TY_DISPLAY_TP_STAT_CHARGING:
        lv_label_set_text(battery_label_, FONT_AWESOME_BATTERY_CHARGING); 
        break;

    case TY_DISPLAY_TP_STAT_BATTERY: {
        uint8_t battery = msg->data[0];
        if (battery >= 100) {
            lv_label_set_text(battery_label_, FONT_AWESOME_BATTERY_FULL);
        } else if (battery >= 70 && battery < 100) {
            lv_label_set_text(battery_label_, FONT_AWESOME_BATTERY_3);
        } else if (battery >= 40 && battery < 70) {
            lv_label_set_text(battery_label_, FONT_AWESOME_BATTERY_2);
        } else if (battery > 10 && battery < 40){
            lv_label_set_text(battery_label_, FONT_AWESOME_BATTERY_1);
        } else {
            lv_label_set_text(battery_label_, FONT_AWESOME_BATTERY_EMPTY);
        }
    } break;


    case TY_DISPLAY_TP_STAT_NET:
        if (msg->data[0]) {
            lv_label_set_text(network_label_, FONT_AWESOME_WIFI);
            // status = TY_STATUS_STANDBY;
            // SetStatus(chat_status_str[status*2 + lang]); 
        } else {
            lv_label_set_text(network_label_, FONT_AWESOME_WIFI_OFF); 
        } 
        break;

    case TY_DISPLAY_TP_CHAT_MODE: 
        mode = msg->data[0];
        lv_label_set_text(notification_label_, chat_mode_str[mode * 2 + lang]); 
        // status = TY_STATUS_STANDBY;
        SetStatus(STANDBY);
        break;

    case TY_DISPLAY_TP_AI_CHAT:
        // SetChatMessage("ai", msg->data);
        SetDynamicMessage(1, msg->data, msg->len);
        break;

    case TY_DISPLAY_TP_HUMAN_CHAT:
        // SetChatMessage("human", msg->data);
        SetDynamicMessage(0, msg->data, msg->len);
        break;

    case TY_DISPLAY_TP_EMOJI:
    case TY_DISPLAY_TP_ASR_EMOJI:
        SetEmotion(msg->data);
        break;

    case TY_DISPLAY_TP_CHAT_STAT: {

        switch (msg->data[0]) {

        case 0:
            SetStatus(STANDBY); 
            SetEmotion("neutral");
            SetChatMessage(NULL, "");
            break;
            
        case 1: 
            SetStatus(LISTENING); 
            SetEmotion("neutral");
            SetChatMessage(NULL, "");
            break;
            
        case 2:
            SetStatus(UPLOADING); 
            break;

        case 3:
            SetStatus(THINKING); 
            break;

        case 4:
            SetStatus(SPEAKING); 
            break;
        }

    } break;
 
    // case TY_DISPLAY_TP_STAT_LISTEN:
    //     status = TY_STATUS_LISTENING;
    //     SetStatus(chat_status_str[status * 2 + lang]);
    //     break;

    // case TY_DISPLAY_TP_STAT_SPEAK:
    //     status = TY_STATUS_SPEAKING;
    //     SetStatus(chat_status_str[status * 2 + lang]);
    //     break;

    // case TY_DISPLAY_TP_STAT_IDLE:
    case TY_DISPLAY_TP_STAT_POWERON:
    case TY_DISPLAY_TP_STAT_ONLINE:
    case TY_DISPLAY_TP_STAT_SLEEP:
        // status = TY_STATUS_STANDBY;
        SetStatus(STANDBY);
        SetEmotion("neutral");
        SetChatMessage(NULL, "");
        break;

    // case TY_DISPLAY_TP_STAT_WAKEUP:
    //     status = TY_STATUS_LISTENING;
    //     SetStatus(chat_status_str[status * 2 + lang]);
    //     break;
    case TY_DISPLAY_TP_STAT_NETCFG:
        // status = TY_STATUS_PROVISIONING;
        SetStatus(PROVISIONING);
        break;

    // case TY_DISPLAY_TP_STAT_POWERON:
    // case TY_DISPLAY_TP_STAT_ONLINE:
    //     status = TY_STATUS_STANDBY;
    //     SetStatus(chat_status_str[status * 2 + lang]);
    //     break;

    case TY_DISPLAY_TP_VOLUME: {
        uint8_t volum = *(uint8_t *)msg->data;

        if (volum >= 70 && volum <= 100) {
            lv_label_set_text(mute_label_, FONT_AWESOME_VOLUME_HIGH);
        } else if (volum >= 40 && volum < 70) {
            lv_label_set_text(mute_label_, FONT_AWESOME_VOLUME_MEDIUM);
        } else if (volum > 10 && volum < 40){
            lv_label_set_text(mute_label_, FONT_AWESOME_VOLUME_LOW);
        } else {
            lv_label_set_text(mute_label_, FONT_AWESOME_VOLUME_MUTE);
        }
        break;
    }
    }
}
