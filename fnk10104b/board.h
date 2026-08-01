// board.h
// Pin map and hardware constants for the Freenove FNK0104B
// ("Freenove ESP32-S3 Display", 2.8" capacitive-touch variant).
//
// The board pairs an ESP32-S3-WROOM (dual-core 240 MHz, 8 MB octal PSRAM,
// 16 MB flash) with:
//   * 2.8" 240x320 ILI9341 TFT on SPI      (pins below; also mirrored in
//     extras/TFT_eSPI_Setup_FNK0104B.h, which is what TFT_eSPI actually reads)
//   * FT6336U capacitive touch controller  (I2C address 0x38)
//   * ES8311 mono audio codec + class-D speaker amplifier (I2S + I2C)
//   * one WS2812 RGB LED, a BOOT button, SD-card slot, battery ADC
//
// The ES8311 and the FT6336U share the same I2C bus (SDA=16 / SCL=15).
// AMY's ES8311 driver takes the bus exclusively while it configures the
// codec and releases it afterwards, so the codec MUST be brought up before
// Wire.begin() claims the pins for the touch controller.  setup() in
// fnk10104b.ino does this in the right order.

#pragma once

// ---- Audio: ES8311 codec on I2S ----------------------------------------
// (control-side defaults -- I2C pins/address, amp-enable GPIO 1 active-low,
//  startup volume -- already default to this board in AMY's src/es8311.h)
#define FNK_I2S_MCLK   4   // codec needs a master clock
#define FNK_I2S_BCLK   5
#define FNK_I2S_WS     7   // LRCLK
#define FNK_I2S_DOUT   8
#define FNK_I2S_DIN    6   // codec ADC out (mic); unused here

// ---- Display: ILI9341 on SPI (documentation only) ----------------------
// TFT_eSPI takes these from its User_Setup.h -- see
// extras/TFT_eSPI_Setup_FNK0104B.h and the README.  Listed here so the
// whole board lives in one file:
//   MISO=13  MOSI=11  SCLK=12  CS=10  DC=46  RST=-1 (board reset)
//   Backlight = GPIO 45, active HIGH
#define FNK_TFT_BL     45

// Native panel orientation is 240x320 portrait; the synth UI runs in
// landscape (TFT_eSPI rotation 1) = 320x240.
#define FNK_TFT_ROTATION  1
#define FNK_HOR_RES    320
#define FNK_VER_RES    240

// ---- Touch: FT6336U on I2C ----------------------------------------------
#define FNK_TOUCH_SDA  16  // shared with the ES8311 codec control port
#define FNK_TOUCH_SCL  15
#define FNK_TOUCH_INT  17  // not used (we poll)
#define FNK_TOUCH_RST  18
#define FNK_TOUCH_ADDR 0x38

// The FT6336U reports coordinates in the panel's native portrait frame
// (x: 0..239, y: 0..319).  These describe how to map them into the
// landscape UI frame.  If touch tracks along the wrong axis on your unit,
// flip these.
#define FNK_TOUCH_SWAP_XY   1  // landscape x = raw y
#define FNK_TOUCH_INVERT_X  0
#define FNK_TOUCH_INVERT_Y  1  // landscape y = 239 - raw x

// ---- Misc ---------------------------------------------------------------
#define FNK_RGB_LED    42  // single WS2812, driven with the core's neopixelWrite()
#define FNK_BOOT_BTN   0
