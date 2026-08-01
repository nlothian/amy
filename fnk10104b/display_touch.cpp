// display_touch.cpp
// TFT_eSPI + LVGL v8 + FT6336U glue for the FNK0104B.  See display_touch.h.

#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <AMY-Arduino.h>
#include "board.h"
#include "display_touch.h"

static TFT_eSPI tft;

// LVGL renders into this buffer in 40-line slices and hands each slice to
// flush_cb.  40 lines keeps each SPI push ~4 ms, shorter than one AMY audio
// block, so audio stays fed during redraws (see flush_cb).
#define DRAW_BUF_LINES 40
static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf1[FNK_HOR_RES * DRAW_BUF_LINES];

static void flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *pixels) {
    // Keep the audio DMA fed while LVGL walks through a redraw.  A full-screen
    // redraw is 6 slices x ~4 ms of SPI; the I2S DMA ring only holds ~32 ms,
    // so without this an animated UI would make the speaker stutter.  Each
    // amy_update() renders one ~5.8 ms audio block (and simply returns fast if
    // the DMA ring is already full).  Same task as loop(), so this is safe.
    amy_update();

    uint32_t w = lv_area_get_width(area);
    uint32_t h = lv_area_get_height(area);
    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t *)&pixels->full, w * h, true);
    tft.endWrite();
    lv_disp_flush_ready(drv);
}

// ---------------------------------------------------------------------------
// FT6336U touch: tiny polling driver.  Registers: 0x02 = number of touches,
// 0x03..0x06 = first touch point (12-bit x / y, big-endian nibbles).

static bool touch_read_raw(uint16_t *x, uint16_t *y) {
    Wire.beginTransmission(FNK_TOUCH_ADDR);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)FNK_TOUCH_ADDR, 5) != 5) return false;
    uint8_t buf[5];
    for (int i = 0; i < 5; ++i) buf[i] = Wire.read();
    if ((buf[0] & 0x0F) == 0) return false;
    *x = ((buf[1] & 0x0F) << 8) | buf[2];
    *y = ((buf[3] & 0x0F) << 8) | buf[4];
    return true;
}

static void touch_cb(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    uint16_t rx, ry;
    if (!touch_read_raw(&rx, &ry)) {
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }
    // Map the panel's native portrait coordinates into the landscape UI.
    int16_t x = rx, y = ry;
#if FNK_TOUCH_SWAP_XY
    int16_t t = x; x = y; y = t;
#endif
#if FNK_TOUCH_INVERT_X
    x = FNK_HOR_RES - 1 - x;
#endif
#if FNK_TOUCH_INVERT_Y
    y = FNK_VER_RES - 1 - y;
#endif
    if (x < 0) x = 0; if (x >= FNK_HOR_RES) x = FNK_HOR_RES - 1;
    if (y < 0) y = 0; if (y >= FNK_VER_RES) y = FNK_VER_RES - 1;
    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PRESSED;
}

// ---------------------------------------------------------------------------

void display_touch_init(void) {
    // Touch controller: hardware reset, then join the (now free) I2C bus.
    pinMode(FNK_TOUCH_RST, OUTPUT);
    digitalWrite(FNK_TOUCH_RST, LOW);
    delay(10);
    digitalWrite(FNK_TOUCH_RST, HIGH);
    delay(50);
    Wire.begin(FNK_TOUCH_SDA, FNK_TOUCH_SCL, 400000);

    tft.begin();
    tft.setRotation(FNK_TFT_ROTATION);
    tft.setSwapBytes(true);  // LVGL emits native-order RGB565; panel wants MSB first
    tft.fillScreen(TFT_BLACK);

    lv_init();
    lv_disp_draw_buf_init(&draw_buf, buf1, NULL, FNK_HOR_RES * DRAW_BUF_LINES);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = FNK_HOR_RES;
    disp_drv.ver_res = FNK_VER_RES;
    disp_drv.flush_cb = flush_cb;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = touch_cb;
    lv_indev_drv_register(&indev_drv);
}
