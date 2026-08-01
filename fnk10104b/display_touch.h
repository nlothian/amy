// display_touch.h
// TFT_eSPI + LVGL + FT6336U glue for the FNK0104B.
//
// Call display_touch_init() once from setup() AFTER the ES8311 codec has
// been configured -- the codec setup needs exclusive use of the I2C bus
// that the touch controller also lives on (see board.h).

#pragma once

void display_touch_init(void);
