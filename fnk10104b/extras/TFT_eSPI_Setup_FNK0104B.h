// TFT_eSPI user setup for the Freenove FNK0104B
// (2.8" 240x320 ILI9341, ESP32-S3, capacitive touch on separate I2C).
//
// Copy this file OVER the TFT_eSPI library's User_Setup.h
// (e.g. ~/Arduino/libraries/TFT_eSPI/User_Setup.h), or add it to
// User_Setups/ and point User_Setup_Select.h at it.
//
// Pin assignments follow Freenove's own TFT_eSPI setup for this board
// (Freenove_ESP32_S3_Display repo, Libraries/FNK0104AB).

#define USER_SETUP_INFO "Freenove FNK0104B 2.8in ILI9341"

// The board's panel wants the alternative ILI9341 init plus BGR order and
// inverted colours -- with the generic ILI9341_DRIVER the colours are wrong.
#define ILI9341_2_DRIVER
#define TFT_RGB_ORDER TFT_BGR
#define TFT_INVERSION_ON

#define TFT_WIDTH  240
#define TFT_HEIGHT 320

// SPI wiring (ESP32-S3)
#define TFT_MISO 13
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_CS   10
#define TFT_DC   46
#define TFT_RST  -1   // panel reset is tied to the board reset

// Backlight
#define TFT_BL   45
#define TFT_BACKLIGHT_ON HIGH

// Fonts (the LVGL UI doesn't use these, but keep TFT_eSPI's defaults usable)
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_GFXFF
#define SMOOTH_FONT

#define SPI_FREQUENCY 40000000
#define USE_HSPI_PORT
