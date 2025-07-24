#include "tuya_ai_display.h"
#include "lvgl.h"

LV_IMG_DECLARE(robot_nature);

static lv_obj_t *gif_full;
static int current_gif_index = -1;

typedef struct {
    const void  *variable;
    const char  *text;
} ai_emotion_t;

//! gif file
static lv_img_dsc_t gif_files[11]; 

#define GIF_EMOTION_FILE_INDEX       1

static const ai_emotion_t gif_emotion[] = {
    {&robot_nature,     "neutral"     },
    /*----------------------------------- */
    {&gif_files[0],     "angry"       },
    {&gif_files[0],     "annoyed"     },
    {&gif_files[1],     "happy"       },
    {&gif_files[2],     "sad"         },
    {&gif_files[3],     "thinking"    },
};


OPERATE_RET gif_img_load(char *filename, lv_img_dsc_t *img_dst)
{
    OPERATE_RET ret = OPRT_COM_ERROR;
    lv_fs_file_t file;
    lv_fs_res_t res;

    res = lv_fs_open(&file, filename, LV_FS_MODE_RD);
    if (res != LV_FS_RES_OK) {
        LV_LOG_ERROR("Failed to open file: %s\n", filename);
        return ret;
    }

    // 读取文件大小
    lv_fs_seek(&file, 0, LV_FS_SEEK_END);  // 移动到文件末尾
    uint32_t file_size;
    lv_fs_tell(&file, &file_size);   // 获取文件大小
    lv_fs_seek(&file, 0, LV_FS_SEEK_SET);   // 移动回文件开头

    // 分配内存以存储文件内容
    uint8_t *buffer = tkl_system_psram_malloc(file_size);
    if (buffer == NULL) {
        LV_LOG_ERROR("Memory allocation failed\n");
        lv_fs_close(&file);
        return ret;
    }

    uint32_t bytes_read;
    res = lv_fs_read(&file, buffer, file_size, &bytes_read);
    if (res != LV_FS_RES_OK || bytes_read != file_size) {
        LV_LOG_ERROR("Failed to read file: %s\n", filename);
        tkl_system_psram_free(buffer);  // 释放内存
    }
    else {
        LV_LOG_WARN("------------------------gif file '%s' load successful !\r\n", filename);
        img_dst->data = buffer;
        img_dst->data_size = file_size;
        ret = OPRT_OK;
    }
    lv_fs_close(&file);
    return ret;
}


void robot_gif_load(void)
{
    int i = 0;

    static bool init = false;

    if (init) {
        return;
    }
    
    char *gif_file_path[] = {
        "/angry.gif",
        "/happy.gif",     //! suprise
        "/sad.gif",   //! happy
        "/query.gif",
    };

    // gif_files[0] = Angry;

    for (i = 0; i < sizeof(gif_file_path) / sizeof(gif_file_path[0]); i++) {
        gif_img_load(gif_file_path[i], &gif_files[i]);
    }

    init = true;
}


static uint8_t robot_emotion_get(char  *emotion)
{
    uint8_t which = 0;

    int i = 0;
    for (i = 0; i < sizeof(gif_emotion)/sizeof(gif_emotion[0]); i++) {
        if (0 == strcasecmp(gif_emotion[i].text, emotion)) {
            bk_printf("find emotion %s\r\n", gif_emotion[i].text);
            which = i;
            break;
        }
    }

    return which;
}


void robot_emotion_flush(char  *emotion)
{
    uint8_t index = 0;

    index = robot_emotion_get(emotion);

    if (current_gif_index == index) {
        return;
    }

    current_gif_index = index;


    lv_gif_set_src(gif_full, gif_emotion[index].variable); 
}


void tuya_robot_init(void)
{
    lv_obj_t * obj = lv_obj_create(lv_scr_act());
    lv_obj_set_size(obj, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_border_width(obj, 0, 0);

    gif_full = lv_gif_create(obj);
    lv_obj_set_size(gif_full, LCD_WIDTH, LCD_HEIGHT);

    robot_emotion_flush("neutral");
}


void tuya_robot_app(TY_DISPLAY_MSG_T *msg)
{
    uint8_t emoji;

    switch (msg->type)
    {
        
    case TY_DISPLAY_TP_EMOJI:
        robot_emotion_flush(msg->data);
        break;    

    case TY_DISPLAY_TP_CHAT_STAT: {
        if (0 == msg->data[0] || 1 == msg->data[0]) {
            robot_emotion_flush("neutral");
        }
    } break;

    case TY_DISPLAY_TP_STAT_NET:
        if (msg->data[0]) {
            robot_gif_load();
        }
        break;    


    default:
        break;
    }
}
