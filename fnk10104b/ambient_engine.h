// ambient_engine.h
// Generative ambient engine on top of AMY for the FNK0104B synth.
//
// Three AMY synths make up the sound:
//   * a slow pad that drifts between diatonic chords,
//   * sparse high "sparkle" notes scattered over the current scale,
//   * a low bass note that follows the chord root.
// A slow "swell" LFO breathes the pad's filter open and closed, and
// AMY's global chorus / reverb / echo do the space-making.
//
// Everything here must be called from ONE task (the Arduino loop task):
// AMY is run single-threaded (multithread=0) so that these amy_add_event()
// calls never race the renderer over voice allocation.  The engine never
// blocks; engine_tick() just checks the clock and fires events when due.

#pragma once

#include <stdint.h>

#define ENGINE_NUM_SCENES 4
#define ENGINE_NUM_SCALES 6
#define ENGINE_NUM_ROOTS 12

typedef struct {
    const char *name;
    // AMY patch numbers (Juno bank, see docs/juno_patches.md)
    uint16_t pad_patch, sparkle_patch, bass_patch;
    // FX character (scaled further by the Space control)
    float reverb_level, reverb_liveness, reverb_damping;
    float chorus_level;
    float echo_level, echo_delay_ms, echo_feedback;
    // Pacing
    uint16_t chord_min_s, chord_max_s;  // hold time between chord changes
    float sparkle_rate;                 // relative sparkle likelihood, 0..1
    // WS2812 accent colour, 0xRRGGBB
    uint32_t color;
} engine_scene_t;

// Bring up AMY state: define the synths, load scene 0, apply FX.
// Call once after amy_start() (and codec init), before the first engine_tick().
void engine_init(void);

// Advance the generator.  Call every loop() pass with millis().
void engine_tick(uint32_t now_ms);

// --- Controls (all safe to call any time from the loop task) -------------
void engine_set_scene(uint8_t idx);      // 0..ENGINE_NUM_SCENES-1
void engine_set_root(uint8_t semitone);  // 0=C .. 11=B
void engine_set_scale(uint8_t idx);      // 0..ENGINE_NUM_SCALES-1
void engine_set_density(uint8_t pct);    // 0..100: activity / chord pacing
void engine_set_brightness(uint8_t pct); // 0..100: pad filter centre
void engine_set_space(uint8_t pct);      // 0..100: reverb / echo amount
void engine_set_volume(uint8_t pct);     // 0..100: master volume
void engine_set_playing(uint8_t on);     // 0 = fade everything out

// --- State for the UI -----------------------------------------------------
const engine_scene_t *engine_scene(uint8_t idx);
uint8_t engine_current_scene(void);
// Roman-numeral + root-note description of the sounding chord, e.g. "IV - F".
const char *engine_chord_text(void);
// 0..100 position of the pad filter swell, for the "breath" indicator.
uint8_t engine_swell_pct(void);
// Increments on every generated note; lets the UI / LED flash on activity.
uint32_t engine_activity_count(void);

extern const char *engine_scale_names[ENGINE_NUM_SCALES];
extern const char *engine_root_names[ENGINE_NUM_ROOTS];
