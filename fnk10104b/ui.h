// ui.h
// LVGL user interface for the FNK0104B ambient synth.
//
// ui_init() builds the whole screen and hooks every control straight into
// the engine (ambient_engine.h).  Call it after display_touch_init() and
// engine_init(); after that the UI runs itself off LVGL timers -- just keep
// lv_timer_handler() pumping from loop().

#pragma once

void ui_init(void);
