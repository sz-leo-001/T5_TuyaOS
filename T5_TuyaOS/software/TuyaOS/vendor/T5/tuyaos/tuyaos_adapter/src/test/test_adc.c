/*
 * test_adc.c
 * Copyright (C) 2024 cc <cc@tuya>
 *
 * Distributed under terms of the MIT license.
 */

#include "cli.h"
#include "cli_tuya_test.h"

#include "bk_saradc.h"
#include <driver/adc.h>
#include "adc_statis.h"
#include <os/os.h>
#include "sys_driver.h"
#include "tuya_cloud_types.h"
#include "tkl_adc.h"
#include "tkl_pinmux.h"

void cli_adc_cmd(char *pcWriteBuffer, int xWriteBufferLen, int argc, char **argv)
{
#define ADC_CONV_TIMES  8

    TUYA_ADC_BASE_CFG_T tkl_cfg;
    INT32_T adc_chan0 = tkl_io_pin_to_func(12, TUYA_IO_TYPE_ADC);
    INT32_T adc_chan1 = tkl_io_pin_to_func(13, TUYA_IO_TYPE_ADC);
    INT32_T adc_chan2 = tkl_io_pin_to_func(24, TUYA_IO_TYPE_ADC);

    tkl_cfg.ch_list.data = BIT(adc_chan0 & 0xFF);
    tkl_cfg.ch_list.data |= BIT(adc_chan1 & 0xFF);
    tkl_cfg.ch_list.data |= BIT(adc_chan2 & 0xFF);

    tkl_cfg.ch_nums = 3;
    tkl_cfg.type = TUYA_ADC_INNER_SAMPLE_VOL;
    tkl_cfg.width = 12;
    tkl_cfg.mode = TUYA_ADC_CONTINUOUS;
    tkl_cfg.conv_cnt = ADC_CONV_TIMES;
    tkl_adc_init(0, &tkl_cfg);

    INT32_T buffer[24] = {0};
    memset(buffer, 0, sizeof(buffer));

    tkl_adc_read_voltage(0, buffer, 24);
    bk_printf("adc input voltage:\r\n");
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < ADC_CONV_TIMES; j++) {
            bk_printf(" %d", *(buffer + i * 4 + j));
        }
        bk_printf("\r\n");
    }
    bk_printf("\r\n");
}


