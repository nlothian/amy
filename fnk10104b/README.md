# AMY Ambient — a self-playing ambient synth for the Freenove FNK0104B

A generative ambient synthesizer for the **Freenove FNK0104B** ("Freenove
ESP32-S3 Display", the 2.8" capacitive-touch variant, sometimes listed as
FNK10104B), built on [AMY](https://github.com/shorepine/amy) with an
[LVGL](https://lvgl.io) touch UI.

Flash it and the board plays itself: a Juno pad drifts between diatonic
chords, sparse bell "sparkles" scatter over the scale, a low bass follows the
chord root, and everything is soaked in AMY's chorus, reverb and echo.  The
touchscreen picks the scene, key and scale, and shapes density, brightness,
space and volume.  The on-board WS2812 LED breathes along with the pad
filter in the scene's colour.

```
+------------------------------------------------------+
| AMY AMBIENT            IVm - F                  [||]  |   title / chord / play-pause
| [ Drift ][ Ethereal ][ Cavern ][ Dawn ]               |   scene selector
|  Root:  [ C  v]      Dens   Brt   Space   Vol        |
|  Scale: [Dorian v]     |     |      |      |         |   key + macro sliders
|  [breath ====    ]     |     |      |      |         |
|  Drift · Juno 74/72/120                          o    |   status / activity
+------------------------------------------------------+
```

## The hardware

The FNK0104B pairs an **ESP32-S3-WROOM** (dual-core 240 MHz, 8 MB octal
PSRAM, 16 MB flash) with everything a tiny synth needs:

| Subsystem | Part | Pins |
|---|---|---|
| Display | 2.8" 240x320 ILI9341, SPI @ 40 MHz | MISO 13, MOSI 11, SCLK 12, CS 10, DC 46, RST -1 (board reset), backlight 45 (active high) |
| Touch | FT6336U capacitive, I2C addr 0x38 | SDA 16, SCL 15, INT 17, RST 18 |
| Audio | ES8311 codec + class-D speaker amp | I2S: MCLK 4, BCLK 5, WS 7, DOUT 8 (DIN 6); control on the same I2C bus; amp enable GPIO 1 (active low) |
| Extras | WS2812 RGB LED | GPIO 42 |

Two hardware quirks drive the structure of this sketch:

* **The codec and the touch controller share one I2C bus.**  AMY's ES8311
  driver takes the bus exclusively while it programs the codec and releases
  the pins afterwards, so `setup()` configures the codec *first* and only
  then lets `Wire.begin()` claim the bus for touch.
* **The panel needs TFT_eSPI's alternative ILI9341 init** (`ILI9341_2_DRIVER`)
  plus BGR colour order and inversion, or the colours come out wrong.

## What's in this directory

| File | What it does |
|---|---|
| `fnk10104b.ino` | Setup (AMY -> codec -> display -> UI) and the single-task main loop |
| `board.h` | Every pin and board constant in one place |
| `ambient_engine.h/.cpp` | The generative engine: scenes, chords, sparkles, bass, swell LFO, FX |
| `display_touch.h/.cpp` | TFT_eSPI + LVGL glue and a minimal FT6336U polling driver |
| `ui.h/.cpp` | The LVGL screen: scene matrix, key dropdowns, macro sliders, readouts |
| `extras/lv_conf.h` | LVGL config (only needed with a stock lvgl install, see below) |
| `extras/TFT_eSPI_Setup_FNK0104B.h` | TFT_eSPI pin setup for this board |

## Building

Tested with **arduino-esp32 3.3.0**, **lvgl 8.4.0**, **TFT_eSPI 2.5.43** and
this AMY tree.

1. **Boards**: install the `esp32` core (Boards Manager).  Board:
   **ESP32S3 Dev Module**, PSRAM: **OPI PSRAM**, Flash Size: **16MB**.
   (arduino-cli FQBN: `esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M`.)
2. **AMY**: install the AMY Synthesizer library (Library Manager), or drop
   this repository into your sketchbook `libraries/` folder.
3. **lvgl v8.4** — either of:
   * *Freenove's bundle* (`Libraries/FNK0104AB/lvgl_v8.4.0.zip` from the
     [Freenove_ESP32_S3_Display](https://github.com/Freenove/Freenove_ESP32_S3_Display)
     repo): works as-is — it hides a preconfigured `lv_conf.h` inside
     `lvgl/src/`, which this sketch is compatible with.
   * *Stock lvgl 8.x* (Library Manager): copy `extras/lv_conf.h` into your
     `libraries/` folder so it sits **next to** (not inside) the `lvgl`
     folder.
4. **TFT_eSPI**: install it (Library Manager or Freenove's zip), then copy
   `extras/TFT_eSPI_Setup_FNK0104B.h` over `libraries/TFT_eSPI/User_Setup.h`.
   (If you use Freenove's TFT_eSPI zip, its `User_Setup_Select.h` instead
   expects Freenove's `TFT_eSPI_Setups/` folder next to the library, with
   `FNK0104AB_2.8_240x320_ILI9341.h` selected — that works too; it's the
   same configuration.)
5. Open `fnk10104b.ino`, build, upload.  You should hear the first chord a
   couple of seconds after boot.

No touch driver library is needed — the sketch talks to the FT6336U
directly over `Wire` (~30 lines in `display_touch.cpp`).

## The scenes

| Scene | Pad | Sparkle | Bass | Character |
|---|---|---|---|---|
| Drift | B23 Orchestral Pad (74) | B21 Space Chimes (72) | B81 Low Dark Strings (120) | warm, slowly moving |
| Ethereal | B56 Ethereal (101) | B75 High Bells (116) | B43 Dark Ensemble (90) | glassy, weightless |
| Cavern | B43 Dark Ensemble (90) | B77 Ping Bell (118) | B81 Low Dark Strings (120) | dark, huge reverb, sparse |
| Dawn | A17 Choir (6) | A26 Celeste (13) | A15 Moving Strings (4) | vocal, brighter, busier |

(Numbers are AMY's Juno-60 factory patch bank — see `docs/juno_patches.md`.)

Each scene sets its own FX character (reverb size/liveness, chorus, echo
time/feedback) and pacing (chord hold time, sparkle likelihood).  The four
sliders then shape it live:

* **Dens** — chord pacing, sparkle probability and the breathing rate
* **Brt** — pad filter centre (the Juno VCF on osc 0 of every pad voice)
* **Space** — reverb amount/liveness and echo send
* **Vol** — AMY master volume

The chord readout shows the sounding degree and root ("IVm - F"); the little
bar under the dropdowns mirrors the filter swell; the dot bottom-right
flashes on every generated note.

## How it holds together (design notes)

**One task does everything.**  AMY runs with `multicore = 1` (oscillator
rendering is split across both S3 cores) but `multithread = 0`, so
`amy_update()` — which executes queued events and renders/writes one ~5.8 ms
audio block — runs on the Arduino loop task, and that same task is the only
one calling `amy_add_event()`.  That makes the engine race-free by
construction (AMY's queue lock covers the delta list, not voice allocation).

**The flush callback pumps audio.**  A full-screen LVGL redraw takes ~6
slices x 4 ms of blocking SPI, but the I2S DMA ring only buffers ~32 ms.
`display_touch.cpp`'s `flush_cb` calls `amy_update()` before pushing each
slice, so even a worst-case redraw keeps the speaker fed.  When the DMA ring
is full, `amy_update()` blocks briefly — which conveniently paces the whole
loop to the audio rate.

**The engine never blocks.**  `engine_tick(millis())` fires three
independent schedules — chord changes (every 8–30 s, density-scaled),
sparkle rolls (every 300 ms, probabilistic) and the filter-swell LFO (every
200 ms) — and note on/offs are staggered a few hundred ms apart using AMY's
own event-time scheduling (`e.time = amy_sysclock() + offset`), so chords
bloom instead of snapping.

**Chord logic:** a random walk over scale degrees (with a 25% pull back to
I) voiced as stacked thirds, folded into a two-octave window around C4, with
an occasional 7th/9th.  Six scales (Ionian, Dorian, Lydian, Aeolian, major/
minor pentatonic) and all twelve roots.

## Verified

* Compiles clean for `esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M`
  (arduino-esp32 3.3.0, lvgl 8.4.0, TFT_eSPI 2.5.43): 79% flash, 19% RAM.
* The engine itself was soak-tested off-device against this AMY tree
  (offline block rendering, ~6 simulated minutes): every scene produces
  audio, all controls sweep safely while playing, pause decays to true
  silence and resumes, and gain staging stays out of clipping at the
  default settings.

## Troubleshooting

* **No sound**: check the serial monitor for `ES8311 codec init FAILED`.
  Most common cause is something calling `Wire.begin()` before the codec is
  configured (order matters — see `board.h`).
* **Wrong colours / inverted display**: make sure the TFT_eSPI setup being
  used is this board's (`ILI9341_2_DRIVER` + `TFT_RGB_ORDER TFT_BGR` +
  `TFT_INVERSION_ON`), not a generic ILI9341 one.
* **Touch moves on the wrong axis**: flip `FNK_TOUCH_SWAP_XY` /
  `FNK_TOUCH_INVERT_X` / `FNK_TOUCH_INVERT_Y` in `board.h` (panel batches
  differ).
* **Audio crackles during heavy UI dragging**: shrink `DRAW_BUF_LINES` in
  `display_touch.cpp` (more frequent audio pumps per redraw) or raise
  `LV_DISP_DEF_REFR_PERIOD` in `lv_conf.h` to lower the frame rate.
