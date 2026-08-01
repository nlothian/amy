// fnk10104b.ino
// A self-playing ambient synthesizer for the Freenove FNK0104B
// ("Freenove ESP32-S3 Display", 2.8" capacitive-touch variant),
// built on the AMY synthesizer library with an LVGL touch UI.
//
// The generative engine (ambient_engine.cpp) drifts through diatonic chords
// on a Juno pad, scatters high sparkle notes over the scale, and holds a low
// bass root -- all soaked in AMY's chorus/reverb/echo.  The touch UI (ui.cpp)
// picks the scene, key and scale and shapes density / brightness / space /
// volume.  The board's WS2812 LED breathes along with the pad filter.
//
// See README.md in this directory for library setup (AMY, lvgl, TFT_eSPI and
// the two config headers in extras/) and a tour of how it all fits together.
//
// Everything -- audio pump, generative engine, LVGL -- runs on the Arduino
// loop task.  AMY is configured single-threaded (multithread=0) so that our
// amy_add_event() calls never race the renderer over voice allocation
// (multicore=1 still splits oscillator rendering across both cores).  The
// LVGL flush callback pumps amy_update() between screen slices so redraws
// can't starve the I2S DMA (see display_touch.cpp).

#include <AMY-Arduino.h>
#include <lvgl.h>
#include "board.h"
#include "ambient_engine.h"
#include "display_touch.h"
#include "ui.h"

void setup() {
  Serial.begin(115200);

  // --- AMY + I2S ---------------------------------------------------------
  amy_config_t amy_config = amy_default_config();
  amy_config.features.default_synths = 0;
  amy_config.features.audio_in = 0;
  amy_config.platform.multicore = 1;   // render across both cores...
  amy_config.platform.multithread = 0; // ...but events + render on this task
  amy_config.audio = AMY_AUDIO_IS_I2S;
  amy_config.i2s_mclk = FNK_I2S_MCLK;  // the ES8311 needs MCLK
  amy_config.i2s_bclk = FNK_I2S_BCLK;
  amy_config.i2s_lrc  = FNK_I2S_WS;
  amy_config.i2s_dout = FNK_I2S_DOUT;
  amy_start(amy_config);  // I2S clocks are running after this returns

  // --- ES8311 codec + speaker amp ----------------------------------------
  // Must happen BEFORE Wire.begin() in display_touch_init(): the codec
  // driver needs exclusive use of the I2C bus it shares with the touch
  // controller (it releases the pins when done).  The AMY_ES8311_* defaults
  // in AMY's es8311.h are this exact board.
#ifdef AMY_CODEC_ES8311
  amy_err_t rc = amy_es8311_status();  // amy_start() already did the init
#else
  amy_err_t rc = amy_es8311_init(AMY_ES8311_I2C_PORT, AMY_ES8311_I2C_SDA, AMY_ES8311_I2C_SCL,
                                 AMY_ES8311_I2C_ADDR, AMY_ES8311_PA_GPIO, AMY_ES8311_PA_ACTIVE_LOW,
                                 AMY_SAMPLE_RATE,
                                 (uint32_t)AMY_SAMPLE_RATE * amy_config.i2s_mclk_mult,
                                 AMY_ES8311_VOLUME);
#endif
  if (rc == AMY_OK) {
    printf("ES8311 codec init OK\n");
  } else {
    // Check wiring / I2C address, and that nothing claimed SDA/SCL first.
    printf("ES8311 codec init FAILED (%d)\n", rc);
  }

  // --- Synth engine, display, UI ------------------------------------------
  engine_init();
  display_touch_init();
  ui_init();
}

// Slowly breathe the board's WS2812 in the scene's colour, following the
// pad-filter swell; new notes add a brief extra glint.
static void led_tick(uint32_t now) {
  static uint32_t next_ms = 0;
  static uint32_t last_activity = 0;
  static uint8_t glint = 0;
  if ((int32_t)(now - next_ms) < 0) return;
  next_ms = now + 50;

  uint32_t a = engine_activity_count();
  if (a != last_activity) { last_activity = a; glint = 80; }
  else if (glint >= 8) glint -= 8; else glint = 0;

  uint32_t c = engine_scene(engine_current_scene())->color;
  // Keep it dim: scale 0..~35% by swell, plus the glint.
  uint32_t level = 20 + ((uint32_t)engine_swell_pct() * 70) / 100 + glint;  // 0..170
  neopixelWrite(FNK_RGB_LED,
                ((c >> 16) & 0xff) * level / 640,
                ((c >> 8) & 0xff) * level / 640,
                (c & 0xff) * level / 640);
}

void loop() {
  // Renders one ~5.8 ms audio block and feeds the I2S DMA; when the DMA ring
  // is full this blocks briefly, pacing the whole loop to the audio rate.
  amy_update();

  uint32_t now = millis();
  engine_tick(now);   // fires chord / sparkle / swell events when due
  lv_timer_handler(); // UI + touch (flush_cb pumps amy_update during redraws)
  led_tick(now);
}
