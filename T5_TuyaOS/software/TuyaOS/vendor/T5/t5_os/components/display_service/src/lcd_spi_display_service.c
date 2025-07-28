// Copyright 2020-2021 Beken
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.


#include <os/os.h>
#include <os/mem.h>
#include <driver/spi.h>
#include <driver/dma.h>
#include <driver/gpio.h>
#include "gpio_driver.h"
#include <driver/lcd.h>
#include <driver/lcd_types.h>
#include <driver/lcd_qspi.h>
#include <driver/qspi.h>
#include <driver/qspi_types.h>
#include <lcd_spi_display_service.h>


#define LCD_SPI_TAG "lcd_spi"

#define LCD_SPI_LOGI(...) BK_LOGI(LCD_SPI_TAG, ##__VA_ARGS__)
#define LCD_SPI_LOGW(...) BK_LOGW(LCD_SPI_TAG, ##__VA_ARGS__)
#define LCD_SPI_LOGE(...) BK_LOGE(LCD_SPI_TAG, ##__VA_ARGS__)
#define LCD_SPI_LOGD(...) BK_LOGD(LCD_SPI_TAG, ##__VA_ARGS__)

#include "tkl_display.h"

TKL_DISP_LL_CTRL_S *tkl_disp_ll_ctrl_get(void);

#if (LCD_SPI_DEVICE_NUM > 1)
#define LCD_SPI_BACKLIGHT_PIN       GPIO_25
#define LCD0_SPI_RESET_PIN          GPIO_6
#define LCD0_SPI_DC_PIN             GPIO_7
#define LCD1_SPI_RESET_PIN          GPIO_45
#define LCD1_SPI_DC_PIN             GPIO_5
#else
#define LCD_SPI_BACKLIGHT_PIN       GPIO_25
#define LCD_SPI_RESET_PIN           GPIO_6
#define LCD_SPI_DC_PIN              GPIO_7
#endif

#define LCD_SPI_DEVICE_CASET        0x2A
#define LCD_SPI_DEVICE_RASET        0x2B
#define LCD_SPI_DEVICE_RAMWR        0x2C

spi_config_t config = {0};

static uint8_t lcd_spi_gpio_is_init = 0;

extern int tkl_display_screen_num(void);

static void lcd_spi_device_gpio_init(void)
{
    bk_printf("%s LCD_SPI_DEVICE_NUM: %d\n", __func__, LCD_SPI_DEVICE_NUM);
    if (lcd_spi_gpio_is_init == 1) {
        LCD_SPI_LOGE("%s have been inited\r\n", __func__);
        return;
    }
    BK_LOG_ON_ERR(bk_gpio_driver_init());


    gpio_config_t config;
    config.io_mode = GPIO_OUTPUT_ENABLE;
    config.pull_mode = GPIO_PULL_DISABLE;
    config.func_mode = GPIO_SECOND_FUNC_DISABLE;

    // TODO:
    TKL_DISP_LL_CTRL_S *ll = tkl_disp_ll_ctrl_get();
    int screen_num = tkl_display_screen_num();
    if (screen_num == 2) {
        bk_printf("dc0 %d,  dc1: %d, io: %d\r\n", ll->dc_pin, ll->dc_pin1, ll->dc_cmd_level1);
        bk_printf("rst0 %d, rst1: %d, io: %d\r\n", ll->rst_pin, ll->rst_pin1, ll->rst_active_level1);

        BK_LOG_ON_ERR(gpio_dev_unmap(ll->rst_pin));
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->rst_pin1));
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->dc_pin));
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->dc_pin1));

        bk_gpio_set_config(ll->rst_pin, &config);
        bk_gpio_set_config(ll->rst_pin1, &config);
        bk_gpio_set_config(ll->dc_pin, &config);
        bk_gpio_set_config(ll->dc_pin1, &config);

        if (!ll->dc_cmd_level) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->dc_pin));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->dc_pin));
        }

        if (!ll->dc_cmd_level1) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->dc_pin1));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->dc_pin1));
        }

        //! reset signal
        if (ll->rst_active_level) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->rst_pin));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->rst_pin));
        }
        if (ll->rst_active_level1) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->rst_pin1));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->rst_pin1));
        }

        rtos_delay_milliseconds(100);

       if (!ll->rst_active_level) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->rst_pin));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->rst_pin));
        }
        if (!ll->rst_active_level1) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->rst_pin1));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->rst_pin1));
        }
        rtos_delay_milliseconds(120);

    } else if (screen_num == 1) {
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->rst_pin));
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->dc_pin));

        bk_gpio_set_config(ll->rst_pin, &config);
        bk_gpio_set_config(ll->dc_pin, &config);

        if (!ll->dc_cmd_level) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->dc_pin));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->dc_pin));
        }

        if (ll->rst_active_level) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->rst_pin));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->rst_pin));
        }
        rtos_delay_milliseconds(100);
        if (!ll->rst_active_level) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->rst_pin));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->rst_pin));
        }
        rtos_delay_milliseconds(120);
    }

    lcd_spi_gpio_is_init = 1;
}

static void lcd_spi_device_gpio_deinit(void)
{
    if (lcd_spi_gpio_is_init == 0) {
        LCD_SPI_LOGE("%s have been deinited\r\n", __func__);
        return;
    }
    // TODO
    TKL_DISP_LL_CTRL_S *ll = tkl_disp_ll_ctrl_get();
    int screen_num = tkl_display_screen_num();
    if (screen_num == 2) {
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->rst_pin));
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->rst_pin1));
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->dc_pin));
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->dc_pin1));
    } else if (screen_num == 1) {
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->rst_pin));
        BK_LOG_ON_ERR(gpio_dev_unmap(ll->dc_pin));
    }
    lcd_spi_gpio_is_init = 0;
}


// #if LCD_SPI_REFRESH_WITH_QSPI

static qspi_driver_t s_lcd_spi[SOC_QSPI_UNIT_NUM] = {
    {
        .hal.hw = (qspi_hw_t *)(SOC_QSPI0_REG_BASE),
    },
#if (SOC_QSPI_UNIT_NUM > 1)
    {
        .hal.hw = (qspi_hw_t *)(SOC_QSPI1_REG_BASE),
    }
#endif
};

static uint8_t s_lcd_spi_flag = 1;
static void lcd_spi_driver_init_with_qspi(qspi_id_t qspi_id, lcd_qspi_clk_t clk)
{
    qspi_config_t lcd_qspi_config;
    os_memset(&lcd_qspi_config, 0, sizeof(lcd_qspi_config));

    if (s_lcd_spi_flag) {
    os_memset(&s_lcd_spi, 0, sizeof(s_lcd_spi));
        s_lcd_spi_flag = 0;
    }
    s_lcd_spi[qspi_id].hal.id = qspi_id;
    qspi_hal_init(&s_lcd_spi[qspi_id].hal);

    switch (clk) {
        case LCD_QSPI_80M:
            lcd_qspi_config.src_clk = QSPI_SCLK_480M;
            lcd_qspi_config.src_clk_div = 5;
            BK_LOG_ON_ERR(bk_qspi_init(qspi_id, &lcd_qspi_config));
            break;

        case LCD_QSPI_64M:
            lcd_qspi_config.src_clk = QSPI_SCLK_320M;
            lcd_qspi_config.src_clk_div = 4;
            BK_LOG_ON_ERR(bk_qspi_init(qspi_id, &lcd_qspi_config));
            break;

        case LCD_QSPI_60M:
            lcd_qspi_config.src_clk = QSPI_SCLK_480M;
            lcd_qspi_config.src_clk_div = 7;
            BK_LOG_ON_ERR(bk_qspi_init(qspi_id, &lcd_qspi_config));
            break;

        case LCD_QSPI_53M:
            lcd_qspi_config.src_clk = QSPI_SCLK_480M;
            lcd_qspi_config.src_clk_div = 8;
            BK_LOG_ON_ERR(bk_qspi_init(qspi_id, &lcd_qspi_config));
            break;

        case LCD_QSPI_48M:
            lcd_qspi_config.src_clk = QSPI_SCLK_480M;
            lcd_qspi_config.src_clk_div = 9;
            BK_LOG_ON_ERR(bk_qspi_init(qspi_id, &lcd_qspi_config));
            break;

        case LCD_QSPI_40M:
            lcd_qspi_config.src_clk = QSPI_SCLK_480M;
            lcd_qspi_config.src_clk_div = 11;
            BK_LOG_ON_ERR(bk_qspi_init(qspi_id, &lcd_qspi_config));
            break;

        case LCD_QSPI_32M:
            lcd_qspi_config.src_clk = QSPI_SCLK_320M;
            lcd_qspi_config.src_clk_div = 9;
            BK_LOG_ON_ERR(bk_qspi_init(qspi_id, &lcd_qspi_config));
            break;

        case LCD_QSPI_30M:
            lcd_qspi_config.src_clk = QSPI_SCLK_480M;
            lcd_qspi_config.src_clk_div = 15;
            BK_LOG_ON_ERR(bk_qspi_init(qspi_id, &lcd_qspi_config));
            break;

        default:
            lcd_qspi_config.src_clk = QSPI_SCLK_480M;
            lcd_qspi_config.src_clk_div = 11;
            BK_LOG_ON_ERR(bk_qspi_init(qspi_id, &lcd_qspi_config));
            break;
    }
}

static void lcd_spi_driver_deinit_with_qspi(qspi_id_t qspi_id)
{
    BK_LOG_ON_ERR(bk_qspi_deinit(qspi_id));
    s_lcd_spi_flag = 1;
}

static void lcd_spi_send_cmd_with_qspi(qspi_id_t qspi_id, uint8_t cmd)
{
    qspi_hal_set_cmd_c_l(&s_lcd_spi[qspi_id].hal, 0);
    qspi_hal_set_cmd_c_h(&s_lcd_spi[qspi_id].hal, 0);
    qspi_hal_set_cmd_c_cfg1(&s_lcd_spi[qspi_id].hal, 0);
    qspi_hal_set_cmd_c_cfg2(&s_lcd_spi[qspi_id].hal, 0);

    qspi_hal_set_cmd_c_h(&s_lcd_spi[qspi_id].hal, cmd);
    qspi_hal_set_cmd_c_cfg1(&s_lcd_spi[qspi_id].hal, 0xC);
    qspi_hal_cmd_c_start(&s_lcd_spi[qspi_id].hal);
    qspi_hal_wait_cmd_done(&s_lcd_spi[qspi_id].hal);
}

static void lcd_spi_send_data_with_qspi_direct_mode(qspi_id_t qspi_id, uint8_t *data, uint32_t data_len)
{
    uint32_t value = 0;

    qspi_hal_set_cmd_c_l(&s_lcd_spi[qspi_id].hal, 0);
    qspi_hal_set_cmd_c_h(&s_lcd_spi[qspi_id].hal, 0);
    qspi_hal_set_cmd_c_cfg1(&s_lcd_spi[qspi_id].hal, 0);
    qspi_hal_set_cmd_c_cfg2(&s_lcd_spi[qspi_id].hal, 0);

    for (uint8_t i = 0; i < data_len; i++) {
        value |= (data[i] << (i * 8));
    }

    qspi_hal_set_cmd_c_h(&s_lcd_spi[qspi_id].hal, value);
    qspi_hal_set_cmd_c_cfg1(&s_lcd_spi[qspi_id].hal, 0x3 << (data_len * 2));
    qspi_hal_cmd_c_start(&s_lcd_spi[qspi_id].hal);
    qspi_hal_wait_cmd_done(&s_lcd_spi[qspi_id].hal);
}

void lcd_spi_send_data_with_qspi_indirect_mode(qspi_id_t qspi_id, uint8_t *data, uint32_t data_len)
{
    uint32_t value = 0;
    uint32_t send_len = 0;
    uint32_t remain_len = data_len;
    uint8_t *data_tmp = data;

    qspi_hal_set_cmd_c_l(&s_lcd_spi[qspi_id].hal, 0);
    qspi_hal_set_cmd_c_h(&s_lcd_spi[qspi_id].hal, 0);
    qspi_hal_set_cmd_c_cfg1(&s_lcd_spi[qspi_id].hal, 0);
    qspi_hal_set_cmd_c_cfg2(&s_lcd_spi[qspi_id].hal, 0);

    while (remain_len > 0) {
        if (remain_len <= 4) {
            lcd_spi_send_data_with_qspi_direct_mode(qspi_id, data, remain_len);
            break;
        }

        value = (data_tmp[3] << 24) | (data_tmp[2] << 16) | (data_tmp[1] << 8) | data_tmp[0];
        remain_len -= 4;
        send_len = remain_len < 0x100 ? remain_len : 0x100;
        qspi_hal_set_cmd_c_h(&s_lcd_spi[qspi_id].hal, value);
        qspi_hal_set_cmd_c_cfg1(&s_lcd_spi[qspi_id].hal, 0x300);
        qspi_hal_set_cmd_c_cfg2(&s_lcd_spi[qspi_id].hal, send_len << 2);
        data_tmp += 4;
        bk_qspi_write(qspi_id, data_tmp, send_len);
        qspi_hal_cmd_c_start(&s_lcd_spi[qspi_id].hal);
        qspi_hal_wait_cmd_done(&s_lcd_spi[qspi_id].hal);
        remain_len -= send_len;
        data_tmp += send_len;
    }
}

static void lcd_spi_send_cmd(uint8_t id, uint8_t cmd)
{
    // TODO

    TKL_DISP_LL_CTRL_S *ll = tkl_disp_ll_ctrl_get();
    int screen_num = tkl_display_screen_num();
    if (screen_num == 2) {
        if (id == 0) {
            if (ll->dc_cmd_level) {
                BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->dc_pin));
            } else {
                BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->dc_pin));
            }
        } else {
            if (ll->dc_cmd_level1) {
                BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->dc_pin1));
            } else {
                BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->dc_pin1));
            }
        }
    } else if (screen_num == 1) {
        if (ll->dc_cmd_level) {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->dc_pin));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->dc_pin));
        }
    }

    if (ll->spi_using_qspi) {
        lcd_spi_send_cmd_with_qspi(id, cmd);
    } else {
        bk_spi_write_bytes(id, &cmd, 1);
    }
}

static void lcd_spi_send_data(uint8_t id, uint8_t *data, uint32_t data_len)
{
    TKL_DISP_LL_CTRL_S *ll = tkl_disp_ll_ctrl_get();
    int screen_num = tkl_display_screen_num();
    if (screen_num == 2) {
        if (id == 0) {
            if (ll->dc_cmd_level) {
                BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->dc_pin));
            } else {
                BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->dc_pin));
            }
        } else {
            if (ll->dc_cmd_level1) {
                BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->dc_pin1));
            } else {
                BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->dc_pin1));
            }
        }
    } else if (screen_num == 1) {
        if (ll->dc_cmd_level) {
            BK_LOG_ON_ERR(bk_gpio_set_output_low(ll->dc_pin));
        } else {
            BK_LOG_ON_ERR(bk_gpio_set_output_high(ll->dc_pin));
        }
    }

    if (ll->spi_using_qspi) {
        lcd_spi_send_data_with_qspi_indirect_mode(id, data, data_len);
        return;
    }

#if CONFIG_SPI_DMA
    if (data_len > 32) {
        bk_spi_dma_write_bytes(id, data, data_len);
    } else {
        bk_spi_write_bytes(id, data, data_len);
    }
#else
    bk_spi_write_bytes(id, data, data_len);
#endif
}

static void lcd_spi_driver_init(spi_id_t id)
{
    bk_spi_driver_init();

    config.role = SPI_ROLE_MASTER;
    config.bit_width = SPI_BIT_WIDTH_8BITS;
    config.polarity = SPI_POLARITY_HIGH;
    config.phase = SPI_PHASE_2ND_EDGE;
    config.wire_mode = SPI_4WIRE_MODE;
    config.baud_rate = 30000000;
    config.bit_order = SPI_MSB_FIRST;

#if CONFIG_SPI_DMA
    config.dma_mode = SPI_DMA_MODE_ENABLE;
    config.spi_tx_dma_chan = bk_dma_alloc(DMA_DEV_GSPI0);
    config.spi_rx_dma_chan = bk_dma_alloc(DMA_DEV_GSPI0_RX);
    config.spi_tx_dma_width = DMA_DATA_WIDTH_8BITS;
    config.spi_rx_dma_width = DMA_DATA_WIDTH_8BITS;
#else
    config.dma_mode = SPI_DMA_MODE_DISABLE;
#endif

    BK_LOG_ON_ERR(bk_spi_init(id, &config));
}

static void lcd_spi_driver_deinit(spi_id_t id)
{
    BK_LOG_ON_ERR(bk_spi_deinit(id));

#if CONFIG_SPI_DMA
    bk_dma_free(DMA_DEV_GSPI0, config.spi_tx_dma_chan);
    bk_dma_free(DMA_DEV_GSPI0_RX, config.spi_rx_dma_chan);
#endif
}

void lcd_spi_backlight_open(void)
{
    BK_LOG_ON_ERR(gpio_dev_unmap(LCD_SPI_BACKLIGHT_PIN));
    gpio_config_t config;
    config.io_mode = GPIO_OUTPUT_ENABLE;
    config.pull_mode = GPIO_PULL_DISABLE;
    config.func_mode = GPIO_SECOND_FUNC_DISABLE;
    bk_gpio_set_config(LCD_SPI_BACKLIGHT_PIN, &config);
    BK_LOG_ON_ERR(bk_gpio_set_output_high(LCD_SPI_BACKLIGHT_PIN));
}
static uint8_t s_disp_x_offset = 0;
static uint8_t s_disp_y_offset = 0;

void lcd_disp_offset_set(uint8_t x_offset, uint8_t y_offset)
{
    s_disp_x_offset = x_offset;
    s_disp_y_offset = y_offset;
}

void lcd_spi_backlight_close(void)
{
    BK_LOG_ON_ERR(bk_gpio_set_output_low(LCD_SPI_BACKLIGHT_PIN));
    bk_gpio_disable_output(LCD_SPI_BACKLIGHT_PIN);
    BK_LOG_ON_ERR(gpio_dev_unmap(LCD_SPI_BACKLIGHT_PIN));
}

#if (LCD_SPI_DEVICE_NUM > 1)
static uint8_t lcd_spi_qspi_is_init = 0;
#endif
void lcd_spi_init(uint8_t id, const lcd_device_t *device)
{
    if (device == NULL) {
        LCD_SPI_LOGE("lcd spi device not found\r\n");
        return;
    }
// TODO

    TKL_DISP_LL_CTRL_S *ll = tkl_disp_ll_ctrl_get();

    if (ll->spi_using_qspi) {
        int screen_num = tkl_display_screen_num();
        if (screen_num == 2) {
            if (lcd_spi_qspi_is_init == 0) {
                lcd_spi_driver_init_with_qspi(LCD_SPI_ID0, device->spi->clk);
                lcd_spi_driver_init_with_qspi(LCD_SPI_ID1, device->spi->clk);
                lcd_spi_qspi_is_init = 1;
            }
        } else if (screen_num == 1) {
            lcd_spi_driver_init_with_qspi(id, device->spi->clk);
        }
    } else {
        lcd_spi_driver_init(id);
    }

    lcd_spi_device_gpio_init();

    if (device->spi->init_cmd != NULL) {
        const lcd_qspi_init_cmd_t *init = device->spi->init_cmd;
        for (uint32_t i = 0; i < device->spi->device_init_cmd_len; i++) {
            if (init->data_len == 0xFE) {
                lcd_disp_offset_set(init->data[0], init->data[1]);
            } else if (init->data_len == 0xFF) {
                rtos_delay_milliseconds(init->data[0]);
            } else {
                lcd_spi_send_cmd(id, init->cmd);
                if (init->data_len != 0) {
                    lcd_spi_send_data(id, (uint8_t *)init->data, init->data_len);
                }
            }
            init++;
        }
    } else {
        LCD_SPI_LOGE("lcd spi device init cmd is null\r\n");
    }

    // lcd_spi_backlight_open();
}

void lcd_spi_deinit(uint8_t id)
{
    TKL_DISP_LL_CTRL_S *ll = tkl_disp_ll_ctrl_get();

    if (ll->spi_using_qspi) {
        lcd_spi_driver_deinit_with_qspi(id);
    } else {
        lcd_spi_driver_deinit(id);
    }

    lcd_spi_device_gpio_deinit();
}

void lcd_spi_display_frame(uint8_t id, uint8_t *frame_buffer, uint32_t width, uint32_t height)
{
    uint8_t column_value[4] = {0};
    uint8_t row_value[4] = {0};
    
    row_value[0]    = 0,
    row_value[1]    = s_disp_y_offset,
    row_value[2]    = ((height + s_disp_y_offset) >> 8) & 0xFF;
    row_value[3]    = ((height + s_disp_y_offset) & 0xFF) - 1;


    column_value[0] = 0;
    column_value[1] = s_disp_x_offset;
    column_value[2] = ((width + s_disp_x_offset) >> 8) & 0xFF,
    column_value[3] = ((width + s_disp_x_offset) & 0xFF) - 1,


    lcd_spi_send_cmd(id, LCD_SPI_DEVICE_CASET);
    lcd_spi_send_data(id, column_value, 4);
    lcd_spi_send_cmd(id, LCD_SPI_DEVICE_RASET);
    lcd_spi_send_data(id, row_value, 4);

    lcd_spi_send_cmd(id, LCD_SPI_DEVICE_RAMWR);
    lcd_spi_send_data(id, frame_buffer, width * height * 2);
}

