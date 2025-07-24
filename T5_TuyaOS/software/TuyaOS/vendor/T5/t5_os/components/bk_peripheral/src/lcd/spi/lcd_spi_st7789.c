#include <common/bk_include.h>
#include <driver/lcd_types.h>


/* ST7789 commands */
#define ST7789_NOP     0x00
#define ST7789_SWRESET 0x01
#define ST7789_RDDID   0x04
#define ST7789_RDDST   0x09

#define ST7789_RDDPM      0x0A // Read display power mode
#define ST7789_RDD_MADCTL 0x0B // Read display MADCTL
#define ST7789_RDD_COLMOD 0x0C // Read display pixel format
#define ST7789_RDDIM      0x0D // Read display image mode
#define ST7789_RDDSM      0x0E // Read display signal mode
#define ST7789_RDDSR      0x0F // Read display self-diagnostic result (ST7789V)

#define ST7789_SLPIN  0x10 // Enter Sleep Mode
#define ST7789_SLPOUT 0x11 // Sleep out
#define ST7789_PTLON  0x12
#define ST7789_NORON  0x13

#define ST7789_INVOFF  0x20
#define ST7789_INVON   0x21
#define ST7789_GAMSET  0x26 // Gamma set
#define ST7789_DISPOFF 0x28
#define ST7789_DISPON  0x29
#define ST7789_CASET   0x2A // Column Address Set
#define ST7789_RASET   0x2B // Row Address Set
#define ST7789_RAMWR   0x2C
#define ST7789_RGBSET  0x2D // Color setting for 4096, 64K and 262K colors
#define ST7789_RAMRD   0x2E

#define ST7789_PTLAR   0x30
#define ST7789_VSCRDEF 0x33 // Vertical scrolling definition (ST7789V)
#define ST7789_TEOFF   0x34 // Tearing effect line off
#define ST7789_TEON    0x35 // Tearing effect line on
#define ST7789_MADCTL  0x36 // Memory lcd_data access control
#define ST7789_IDMOFF  0x38 // Idle mode off
#define ST7789_IDMON   0x39 // Idle mode on
#define ST7789_COLMOD  0x3A
#define ST7789_RAMWRC  0x3C // Memory write continue (ST7789V)
#define ST7789_RAMRDC  0x3E // Memory read continue (ST7789V)

#define ST7789_RAMCTRL   0xB0 // RAM control
#define ST7789_RGBCTRL   0xB1 // RGB control
#define ST7789_PORCTRL   0xB2 // Porch control
#define ST7789_FRCTRL1   0xB3 // Frame rate control
#define ST7789_PARCTRL   0xB5 // Partial mode control
#define ST7789_GCTRL     0xB7 // Gate control
#define ST7789_GTADJ     0xB8 // Gate on timing adjustment
#define ST7789_DGMEN     0xBA // Digital gamma enable
#define ST7789_VCOMS     0xBB // VCOMS setting
#define ST7789_LCMCTRL   0xC0 // LCM control
#define ST7789_IDSET     0xC1 // ID setting
#define ST7789_VDVVRHEN  0xC2 // VDV and VRH command enable
#define ST7789_VRHS      0xC3 // VRH set
#define ST7789_VDVSET    0xC4 // VDV setting
#define ST7789_VCMOFSET  0xC5 // VCOMS offset set
#define ST7789_FRCTR2    0xC6 // FR Control 2
#define ST7789_CABCCTRL  0xC7 // CABC control
#define ST7789_REGSEL1   0xC8 // Register value section 1
#define ST7789_REGSEL2   0xCA // Register value section 2
#define ST7789_PWMFRSEL  0xCC // PWM frequency selection
#define ST7789_PWCTRL1   0xD0 // Power control 1
#define ST7789_VAPVANEN  0xD2 // Enable VAP/VAN signal output
#define ST7789_CMD2EN    0xDF // Command 2 enable
#define ST7789_PVGAMCTRL 0xE0 // Positive voltage gamma control
#define ST7789_NVGAMCTRL 0xE1 // Negative voltage gamma control
#define ST7789_DGMLUTR   0xE2 // Digital gamma look-up table for red
#define ST7789_DGMLUTB   0xE3 // Digital gamma look-up table for blue
#define ST7789_GATECTRL  0xE4 // Gate control
#define ST7789_SPI2EN    0xE7 // SPI2 enable
#define ST7789_PWCTRL2   0xE8 // Power control 2
#define ST7789_EQCTRL    0xE9 // Equalize time control
#define ST7789_PROMCTRL  0xEC // Program control
#define ST7789_PROMEN    0xFA // Program mode enable
#define ST7789_NVMSET    0xFC // NVM setting
#define ST7789_PROMACT   0xFE // Program action

static const lcd_qspi_init_cmd_t st7789_init_cmds[] =
{
    // {ST7789_SWRESET,    {0x00}, 0},                         // Software reset
    // {0x00,              {0x64}, 0xFF},                      // sleep
    // {ST7789_SLPOUT,     {0x00}, 0},                         // Exit sleep mode
    // {0x00,              {0x32}, 0xFF},                      // sleep
    // {ST7789_COLMOD,     {0x55}, 1},                         // Set colour mode to 16 bit
    // {0x00,              {0x0A}, 0xFF},                      // sleep
    // {ST7789_VCMOFSET,   {0x1a}, 1},                         // VCOM
    // {ST7789_PORCTRL,    {0x0c, 0x0c, 0x00, 0x33, 0x33}, 5}, // Porch Setting
    // {ST7789_GCTRL,      {0x56}, 1},                         // Gate Control
    // {ST7789_VCOMS,      {0x18}, 1},                         // VCOMS setting
    // {ST7789_LCMCTRL,    {0x2c}, 1},                         // LCM control
    // {ST7789_VDVVRHEN,   {0x01}, 1},                         // VDV and VRH command enable
    // {ST7789_VRHS,       {0x1f}, 1},                         // VRH set
    // {ST7789_VDVSET,     {0x20}, 1},                         // VDV setting
    // {ST7789_FRCTR2,     {0x0f}, 1},                         // FR Control 2
    // {ST7789_PWCTRL1,    {0xa6, 0xa1}, 2},                   // Power control 1
    // {ST7789_PWCTRL2,    {0x03}, 1},                         // Power control 2
    // // {ST7789_EQCTRL,     {0x09,  0x09, 0x08}, 3},         // Equalize time control
    // {ST7789_MADCTL,     {0x00}, 1},  // Set MADCTL: row then column, refresh is bottom to top
    // {ST7789_PVGAMCTRL,  {0xd0, 0x0d, 0x14, 0x0b, 0x0b, 0x07, 0x3a, 0x44, 0x50, 0x08, 0x13, 0x13, 0x2d, 0x32}, 14}, // Positive voltage gamma control
    // {ST7789_NVGAMCTRL,  {0xd0, 0x0d, 0x14, 0x0b, 0x0b, 0x07, 0x3a, 0x44, 0x50, 0x08, 0x13, 0x13, 0x2d, 0x32}, 14}, // Negative voltage gamma control
    // {ST7789_SPI2EN,     {0x00}, 0},                         // Normal display on, then 10 ms delay
    // {ST7789_INVON,      {0x00}, 0},                         // 
    // {0x00,              {0xA},  0xFF},                      // sleep
    // {ST7789_DISPON,     {0x00}, 0},                         // Main screen turn on, then wait 500 ms
    // {0x00,              {0x0A}, 0xFF},                      // sleep

    {ST7789_SLPOUT,     {0x00}, 0},                         // Exit sleep mode
    {0x00,              {0x64}, 0xFF},                      // sleep
    {ST7789_CASET,      {0x00, 0x00, 0x00, 0xef}, 4},       //Column address set
    {ST7789_RASET,      {0x00, 0x28, 0x01, 0x17}, 4},       //Row address set
    {ST7789_PORCTRL,    {0x0c, 0x0c, 0x00, 0x33, 0x33}, 5}, // Porch Setting
    {ST7789_INVOFF,     {0x00}, 0},                         // Display Inversion Off
    {ST7789_GCTRL,      {0x56}, 1},                         // Gate Control
    {ST7789_VCOMS,      {0x18}, 1},                         // VCOMS setting
    {ST7789_LCMCTRL,    {0x2c}, 1},                         // LCM control
    {ST7789_VDVVRHEN,   {0x01}, 1},                         // VDV and VRH command enable
    {ST7789_VDVSET,     {0x20}, 1},                         // VDV setting
    {ST7789_FRCTR2,     {0x0f}, 1},                         // FR Control 2
    {ST7789_PWCTRL1,    {0xa6, 0xa1}, 2},                   // Power control 1
    {ST7789_PVGAMCTRL,  {0xd0, 0x0d, 0x14, 0x0b, 0x0b, 0x07, 0x3a, 0x44, 0x50, 0x08, 0x13, 0x13, 0x2d, 0x32}, 14}, // Positive voltage gamma control
    {ST7789_NVGAMCTRL,  {0xd0, 0x0d, 0x14, 0x0b, 0x0b, 0x07, 0x3a, 0x44, 0x50, 0x08, 0x13, 0x13, 0x2d, 0x32}, 14}, // Negative voltage gamma control
    {ST7789_MADCTL,     {0x00}, 1},                         // Memory data access control
    {ST7789_COLMOD,     {0x55}, 1},                         // Set colour mode to 16 bit
    {ST7789_SPI2EN,     {0x00}, 1},                         // SPI2 enable
    {ST7789_INVON,      {0x00}, 0},                         // Display inversion on
    {ST7789_DISPON,     {0x00}, 0},                         // Display on
};


static const lcd_spi_t lcd_spi_st7789_config =
{
    .clk = LCD_QSPI_48M,
    .init_cmd = st7789_init_cmds,
    .device_init_cmd_len = sizeof(st7789_init_cmds) / sizeof (lcd_qspi_init_cmd_t),
};

const lcd_device_t lcd_device_st7789 =
{
    .id = LCD_DEVICE_ST7789,
    .name = "st7789",
    .type = LCD_TYPE_SPI,
    .ppi = PIXEL_240 << 16 | PIXEL_240,
    .spi = &lcd_spi_st7789_config,
    .init = NULL,
    .lcd_off = NULL,
};
