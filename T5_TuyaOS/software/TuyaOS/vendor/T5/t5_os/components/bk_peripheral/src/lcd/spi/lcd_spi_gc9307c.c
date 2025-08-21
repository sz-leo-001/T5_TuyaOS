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

#include <common/bk_include.h>
#include <driver/lcd_types.h>


#define GC9307C_TFTWIDTH 240  ///< Display width in pixels
#define GC9307C_TFTHEIGHT 320 ///< Display height in pixels



static const lcd_qspi_init_cmd_t gc9307c_init_cmds [] =
{
{0xFE, {}, 0},
{0xEF, {}, 0},
{0x36, {0x48}, 1},
{0x3A, {0x05}, 1},
{0x85, {0xC0}, 1},
{0x86, {0x98}, 1},
{0x87, {0x28}, 1},
{0x89, {0x33}, 1},
{0x8B, {0x84}, 1},
{0x8D, {0x3B}, 1},
{0x8E, {0x0F}, 1},
{0x8F, {0x70}, 1},
{0xE8, {0x13, 0x17}, 2},
{0xEC, {0x57, 0x07, 0xFF}, 3},
{0xED, {0x18, 0x09}, 2},
{0xC9, {0x10}, 1},
{0xFF, {0x61}, 1},
{0x99, {0x3A}, 1},
{0x9D, {0x43}, 1},
{0x98, {0x3E}, 1},
{0x9C, {0x4B}, 1},
{0xF0, {0x06, 0x08, 0x08, 0x06, 0x05, 0x1D}, 6},
{0xF2, {0x00, 0x01, 0x09, 0x07, 0x04, 0x23}, 6},
{0xF1, {0x3B, 0x68, 0x66, 0x36, 0x35, 0x2F}, 6},
{0xF3, {0x37, 0x6A, 0x66, 0x37, 0x35, 0x35}, 6},
{0xFA, {0x80, 0x0F}, 2},
{0xBE, {0x11}, 1},
{0xCB, {0x02}, 1},
{0xCD, {0x22}, 1},
{0x9B, {0xFF}, 1},
{0x35, {0x00}, 1},
{0x44, {0x00, 0x0A}, 2},
{0x11, {}, 0},
{0, {200}, 0xFF}, // 延迟 200ms
{0x29, {}, 0},
{0x2C, {}, 0},
{0, {200}, 0xFF}, // 延迟 200ms
};

static const lcd_spi_t lcd_spi_gc9307c_config =
{
    .clk = LCD_QSPI_48M,
    .init_cmd = gc9307c_init_cmds,
    .device_init_cmd_len = sizeof(gc9307c_init_cmds) / sizeof (lcd_qspi_init_cmd_t),
};

const lcd_device_t lcd_device_gc9307c =
{
    .id = LCD_DEVICE_GC9307C,
    .name = "gc9d01",
    .type = LCD_TYPE_SPI,
    .ppi = GC9307C_TFTWIDTH << 16 | GC9307C_TFTWIDTH,
    .spi = &lcd_spi_gc9307c_config,
    .init = NULL,
    .lcd_off = NULL,
};


