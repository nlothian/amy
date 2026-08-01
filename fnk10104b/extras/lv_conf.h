/**
 * lv_conf.h for the FNK0104B ambient synth (LVGL v8.3/v8.4).
 *
 * Copy this file to your Arduino libraries folder so it sits NEXT TO the
 * lvgl library folder (e.g. ~/Arduino/libraries/lv_conf.h) -- that is where
 * lvgl looks for it.
 *
 * Only the settings this project needs are set here; everything else takes
 * lvgl's built-in default from lv_conf_internal.h.
 */

#if 1 /* Set this to "1" to enable the content */

#ifndef LV_CONF_H
#define LV_CONF_H

/* 16-bit RGB565 to match the ILI9341; TFT_eSPI does the byte swap on push,
 * so keep LVGL's own swap off. */
#define LV_COLOR_DEPTH 16
#define LV_COLOR_16_SWAP 0

/* LVGL's heap for widgets/styles. 48 KB is comfortable for this UI. */
#define LV_MEM_CUSTOM 0
#define LV_MEM_SIZE (48U * 1024U)

/* Drive LVGL's clock straight from the Arduino millisecond timer so no
 * lv_tick_inc() interrupt is needed. */
#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE "Arduino.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())

/* Refresh/input polling period, ms.  30 ms = ~33 fps, plenty for this UI
 * and leaves the CPU to the synth. */
#define LV_DISP_DEF_REFR_PERIOD 30
#define LV_INDEV_DEF_READ_PERIOD 30

/* Fonts used by ui.cpp. */
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

#endif /* LV_CONF_H */

#endif /* End of "Content enable" */
