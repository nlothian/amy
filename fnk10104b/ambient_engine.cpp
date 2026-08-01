// ambient_engine.cpp
// Generative ambient engine for the FNK0104B synth.  See ambient_engine.h.

#include <AMY-Arduino.h>
#include <string.h>
#include <math.h>
#include "ambient_engine.h"

// AMY synth (instrument) slots.
#define SYNTH_PAD     1
#define SYNTH_SPARKLE 2
#define SYNTH_BASS    3

#define PAD_VOICES     4   // Juno voices are 5 oscs each; 8 voices total is
#define SPARKLE_VOICES 3   // comfortable for the S3 rendering on both cores.
#define BASS_VOICES    1

#define MAX_CHORD_NOTES 4

// ---------------------------------------------------------------------------
// Scenes.  Patch numbers are the Juno-60 factory bank (docs/juno_patches.md).
static const engine_scene_t scenes[ENGINE_NUM_SCENES] = {
    // name       pad  spk  bass  rev  live  damp  chor  echo  e_ms  e_fb  ch_s     spark  color
    { "Drift",     74,  72, 120, 0.7f, 0.92f, 0.5f, 0.5f, 0.15f, 750, 0.35f, 10, 20, 0.55f, 0x2060ff },
    { "Ethereal", 101, 116,  90, 0.9f, 0.95f, 0.4f, 0.6f, 0.25f, 940, 0.45f, 12, 24, 0.45f, 0x8030ff },
    { "Cavern",    90, 118, 120, 1.0f, 0.97f, 0.6f, 0.3f, 0.30f, 1250, 0.5f, 14, 28, 0.30f, 0x00b090 },
    { "Dawn",       6,  13,   4, 0.6f, 0.90f, 0.45f, 0.7f, 0.10f, 620, 0.30f, 8, 18, 0.65f, 0xff8020 },
};

// Scale interval sets (semitones from the root).
static const uint8_t scale_ionian[]   = {0, 2, 4, 5, 7, 9, 11};
static const uint8_t scale_dorian[]   = {0, 2, 3, 5, 7, 9, 10};
static const uint8_t scale_lydian[]   = {0, 2, 4, 6, 7, 9, 11};
static const uint8_t scale_aeolian[]  = {0, 2, 3, 5, 7, 8, 10};
static const uint8_t scale_majpent[]  = {0, 2, 4, 7, 9};
static const uint8_t scale_minpent[]  = {0, 3, 5, 7, 10};
static const struct { const uint8_t *iv; uint8_t len; } scales[ENGINE_NUM_SCALES] = {
    { scale_ionian, 7 }, { scale_dorian, 7 }, { scale_lydian, 7 },
    { scale_aeolian, 7 }, { scale_majpent, 5 }, { scale_minpent, 5 },
};

const char *engine_scale_names[ENGINE_NUM_SCALES] = {
    "Ionian", "Dorian", "Lydian", "Aeolian", "Maj pent", "Min pent",
};
const char *engine_root_names[ENGINE_NUM_ROOTS] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B",
};
static const char *roman[7] = { "I", "II", "III", "IV", "V", "VI", "VII" };

// ---------------------------------------------------------------------------
// State
static struct {
    uint8_t scene, root, scale;
    uint8_t density, brightness, space, volume;  // 0..100
    uint8_t playing;

    uint8_t degree;                       // current chord degree in the scale
    int8_t pad_notes[MAX_CHORD_NOTES];    // sounding pad notes, -1 = none
    uint32_t pad_note_on[MAX_CHORD_NOTES];// AMY-clock time each was scheduled on
    uint8_t num_pad_notes;
    int8_t bass_note;                     // -1 = none
    uint32_t bass_note_on;
    char chord_text[16];

    uint32_t last_tick_ms;                // most recent engine_tick() clock
    uint32_t next_chord_ms, next_sparkle_ms, next_swell_ms;
    float swell_phase;                    // radians
    uint8_t swell_pct;
    uint32_t activity;
} st;

// Tiny xorshift PRNG so note choices don't depend on core rand().
static uint32_t rng_state = 0x243F6A88;
static uint32_t rng(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}
static float frnd(void) { return (float)(rng() >> 8) / 16777216.0f; }  // [0,1)
static uint32_t rnd_range(uint32_t lo, uint32_t hi) {  // [lo,hi]
    return lo + (rng() % (hi - lo + 1));
}

// ---------------------------------------------------------------------------
// AMY event helpers.  All events flow through here; times are AMY clock ms.

static void send_note(uint8_t synth, int8_t note, float vel, uint32_t at_ms, float pan) {
    amy_event e = amy_default_event();
    e.time = at_ms;
    e.synth = synth;
    e.midi_note = note;
    e.velocity = vel;
    if (pan >= 0) e.pan_coefs[COEF_CONST] = pan;
    amy_add_event(&e);
    if (vel > 0) st.activity++;
}

static void all_notes_off(uint8_t synth) {
    // velocity 0 with no note = all notes off for the synth
    amy_event e = amy_default_event();
    e.synth = synth;
    e.velocity = 0;
    amy_add_event(&e);
}

static void load_patch(uint8_t synth, uint16_t patch, uint16_t voices) {
    amy_event e = amy_default_event();
    e.synth = synth;
    e.patch_number = patch;
    e.num_voices = voices;
    amy_add_event(&e);
}

static void apply_fx(void) {
    const engine_scene_t *sc = &scenes[st.scene];
    float space01 = st.space / 100.0f;
    amy_event e = amy_default_event();
    e.reverb_level = sc->reverb_level * (0.2f + 1.0f * space01);
    e.reverb_liveness = fminf(0.985f, sc->reverb_liveness + 0.04f * space01);
    e.reverb_damping = sc->reverb_damping;
    e.chorus_level = sc->chorus_level;
    e.echo_max_delay_ms = 1500;
    e.echo_delay_ms = sc->echo_delay_ms;
    e.echo_feedback = sc->echo_feedback;
    e.echo_level = sc->echo_level * space01;
    amy_add_event(&e);
}

static void apply_volume(void) {
    amy_event e = amy_default_event();
    e.volume[0] = 1.5f * (st.volume / 100.0f);  // AMY default volume is 1.0
    amy_add_event(&e);
}

// Pad filter cutoff from the Brightness control, breathed by the swell LFO.
// The Juno patches put their VCF on osc 0 of each voice.
static void apply_pad_filter(float lfo) {  // lfo in [-1, 1]
    float base_hz = 180.0f * exp2f(3.5f * (st.brightness / 100.0f));
    amy_event e = amy_default_event();
    e.synth = SYNTH_PAD;
    e.osc = 0;
    e.filter_freq_coefs[COEF_CONST] = base_hz * exp2f(0.7f * lfo);
    amy_add_event(&e);
}

// ---------------------------------------------------------------------------
// Chord generation

// Fold a MIDI note into [lo, hi] by octaves.
static int8_t fold(int note, int lo, int hi) {
    while (note > hi) note -= 12;
    while (note < lo) note += 12;
    return (int8_t)note;
}

static void update_chord_text(void) {
    const uint8_t *iv = scales[st.scale].iv;
    uint8_t n = scales[st.scale].len;
    uint8_t chord_root_pc = (st.root + iv[st.degree]) % 12;
    // Minor/major third decides the numeral's case (pentatonics get a dash).
    int third = iv[(st.degree + 2) % n] - iv[st.degree];
    if (third < 0) third += 12;
    const char *numeral = roman[st.degree % 7];
    char qual[4] = "";
    if (third == 3) strcpy(qual, "m");
    else if (third != 4) strcpy(qual, "*");  // sus / open voicing
    snprintf(st.chord_text, sizeof(st.chord_text), "%s%s - %s",
             numeral, qual, engine_root_names[chord_root_pc]);
}

static void change_chord(uint32_t now_ms) {
    const engine_scene_t *sc = &scenes[st.scene];
    const uint8_t *iv = scales[st.scale].iv;
    uint8_t n = scales[st.scale].len;
    uint32_t amy_now = amy_sysclock();

    // Random-walk the degree; drift home to I about a quarter of the time.
    if (frnd() < 0.25f) {
        st.degree = 0;
    } else {
        static const int8_t moves[] = { -2, -1, 1, 2, 3 };
        int d = st.degree + moves[rng() % 5];
        st.degree = (uint8_t)((d % n + n) % n);
    }

    // Release the old chord, gently staggered.  Never schedule a note-off
    // before its own (possibly still pending) note-on has fired, or the off
    // lands first and the note sticks on forever.
    for (int i = 0; i < st.num_pad_notes; ++i)
        if (st.pad_notes[i] >= 0) {
            uint32_t at = amy_now;
            if ((int32_t)(st.pad_note_on[i] + 150 - at) > 0) at = st.pad_note_on[i] + 150;
            send_note(SYNTH_PAD, st.pad_notes[i], 0, at + i * 350, -1);
        }

    // Voice the new one: stacked thirds off the degree, folded around C3-C5.
    int root_midi = 48 + st.root;
    uint8_t stack = (frnd() < 0.4f) ? 4 : 3;  // sometimes add the 7th/9th
    st.num_pad_notes = 0;
    for (uint8_t k = 0; k < stack && st.num_pad_notes < MAX_CHORD_NOTES; ++k) {
        int idx = st.degree + 2 * k;
        int note = root_midi + iv[idx % n] + 12 * (idx / n);
        int8_t folded = fold(note, 46, 74);
        int dup = 0;  // folding can create unisons; skip them
        for (int i = 0; i < st.num_pad_notes; ++i)
            if (st.pad_notes[i] == folded) dup = 1;
        if (dup) continue;
        st.pad_notes[st.num_pad_notes++] = folded;
    }
    for (int i = 0; i < st.num_pad_notes; ++i) {
        st.pad_note_on[i] = amy_now + 500 + i * rnd_range(300, 550);
        send_note(SYNTH_PAD, st.pad_notes[i], 0.22f + 0.12f * frnd(),
                  st.pad_note_on[i], -1);
    }

    // Bass follows the chord root, one octave-ish down; retrigger only on change.
    int8_t new_bass = fold(24 + st.root + iv[st.degree], 30, 43);
    if (new_bass != st.bass_note) {
        if (st.bass_note >= 0) {
            uint32_t at = amy_now;
            if ((int32_t)(st.bass_note_on + 150 - at) > 0) at = st.bass_note_on + 150;
            send_note(SYNTH_BASS, st.bass_note, 0, at + 250, -1);
        }
        st.bass_note_on = amy_now + 800;
        send_note(SYNTH_BASS, new_bass, 0.30f, st.bass_note_on, -1);
        st.bass_note = new_bass;
    }

    update_chord_text();

    // Density shortens the hold time between chords.
    float dens01 = st.density / 100.0f;
    uint32_t hold_s = sc->chord_min_s +
        (uint32_t)((sc->chord_max_s - sc->chord_min_s) * (1.0f - dens01));
    st.next_chord_ms = now_ms + hold_s * 1000 + rnd_range(0, 2500);
}

static void maybe_sparkle(uint32_t now_ms) {
    const engine_scene_t *sc = &scenes[st.scene];
    st.next_sparkle_ms = now_ms + 300;
    float p = (st.density / 100.0f) * sc->sparkle_rate * 0.35f;
    if (frnd() >= p) return;

    const uint8_t *iv = scales[st.scale].iv;
    uint8_t n = scales[st.scale].len;
    // A scale tone one or two octaves above the pad register.
    int note = 60 + st.root + iv[rng() % n] + 12 * (frnd() < 0.35f ? 2 : 1);
    int8_t folded = fold(note, 64, 96);
    uint32_t at = amy_sysclock() + rnd_range(0, 400);
    send_note(SYNTH_SPARKLE, folded, 0.08f + 0.20f * frnd(), at,
              0.15f + 0.7f * frnd());  // scatter across the stereo field
    // The bell patches decay on their own, but release the voice anyway so
    // held-silent voices don't pile up.
    send_note(SYNTH_SPARKLE, folded, 0, at + 1500, -1);
}

static void tick_swell(uint32_t now_ms) {
    st.next_swell_ms = now_ms + 200;
    // Breathe faster when denser: one full breath every 22s down to 9s.
    float period_s = 22.0f - 13.0f * (st.density / 100.0f);
    st.swell_phase += (2.0f * (float)M_PI) * 0.2f / period_s;
    if (st.swell_phase > 2.0f * (float)M_PI) st.swell_phase -= 2.0f * (float)M_PI;
    float lfo = sinf(st.swell_phase);
    st.swell_pct = (uint8_t)(50.0f + 49.0f * lfo);
    apply_pad_filter(lfo);
}

// ---------------------------------------------------------------------------
// Public API

void engine_init(void) {
    memset(&st, 0, sizeof(st));
    st.density = 50;
    st.brightness = 55;
    st.space = 60;
    st.volume = 65;
    st.playing = 1;
    st.bass_note = -1;
    for (int i = 0; i < MAX_CHORD_NOTES; ++i) st.pad_notes[i] = -1;
    strcpy(st.chord_text, "-");
    rng_state ^= amy_sysclock() | 1;

    amy_event e = amy_default_event();
    e.reset_osc = RESET_AMY;
    amy_add_event(&e);

    const engine_scene_t *sc = &scenes[st.scene];
    load_patch(SYNTH_PAD, sc->pad_patch, PAD_VOICES);
    load_patch(SYNTH_SPARKLE, sc->sparkle_patch, SPARKLE_VOICES);
    load_patch(SYNTH_BASS, sc->bass_patch, BASS_VOICES);
    apply_fx();
    apply_volume();
    apply_pad_filter(0);

    // First chord shortly after boot, once the codec is up and settled.
    st.next_chord_ms = 1500;
    st.next_sparkle_ms = 4000;
    st.next_swell_ms = 1000;
}

void engine_tick(uint32_t now_ms) {
    st.last_tick_ms = now_ms;
    if (!st.playing) return;
    if ((int32_t)(now_ms - st.next_chord_ms) >= 0) change_chord(now_ms);
    if ((int32_t)(now_ms - st.next_sparkle_ms) >= 0) maybe_sparkle(now_ms);
    if ((int32_t)(now_ms - st.next_swell_ms) >= 0) tick_swell(now_ms);
}

// Stop everything: sounding notes now, and a second sweep after the longest
// possible pending note-on stagger (~2.2 s) so scheduled-but-not-yet-fired
// notes can't sneak back in and drone forever.  Callers that restart the
// music must therefore delay the next chord past CHORD_RESTART_DELAY_MS.
#define SILENCE_SWEEP_MS       2300
#define CHORD_RESTART_DELAY_MS 2500

static void all_notes_off_at(uint8_t synth, uint32_t at_ms) {
    amy_event e = amy_default_event();
    e.time = at_ms;
    e.synth = synth;
    e.velocity = 0;
    amy_add_event(&e);
}

static void silence_all(void) {
    uint32_t sweep = amy_sysclock() + SILENCE_SWEEP_MS;
    all_notes_off(SYNTH_PAD);
    all_notes_off(SYNTH_SPARKLE);
    all_notes_off(SYNTH_BASS);
    all_notes_off_at(SYNTH_PAD, sweep);
    all_notes_off_at(SYNTH_SPARKLE, sweep);
    all_notes_off_at(SYNTH_BASS, sweep);
    for (int i = 0; i < MAX_CHORD_NOTES; ++i) st.pad_notes[i] = -1;
    st.num_pad_notes = 0;
    st.bass_note = -1;
}

void engine_set_scene(uint8_t idx) {
    if (idx >= ENGINE_NUM_SCENES || idx == st.scene) return;
    silence_all();
    st.scene = idx;
    const engine_scene_t *sc = &scenes[idx];
    load_patch(SYNTH_PAD, sc->pad_patch, PAD_VOICES);
    load_patch(SYNTH_SPARKLE, sc->sparkle_patch, SPARKLE_VOICES);
    load_patch(SYNTH_BASS, sc->bass_patch, BASS_VOICES);
    apply_fx();
    apply_pad_filter(0);
    // Wait out the silence sweep so it can't clip the incoming chord.
    st.next_chord_ms = st.last_tick_ms + CHORD_RESTART_DELAY_MS;
}

void engine_set_root(uint8_t semitone) {
    if (semitone >= ENGINE_NUM_ROOTS) return;
    st.root = semitone;
    st.next_chord_ms = 0;
}

void engine_set_scale(uint8_t idx) {
    if (idx >= ENGINE_NUM_SCALES) return;
    st.scale = idx;
    st.degree = 0;
    st.next_chord_ms = 0;
}

void engine_set_density(uint8_t pct) { st.density = pct > 100 ? 100 : pct; }
void engine_set_brightness(uint8_t pct) {
    st.brightness = pct > 100 ? 100 : pct;
    apply_pad_filter(sinf(st.swell_phase));
}
void engine_set_space(uint8_t pct) {
    st.space = pct > 100 ? 100 : pct;
    apply_fx();
}
void engine_set_volume(uint8_t pct) {
    st.volume = pct > 100 ? 100 : pct;
    apply_volume();
}

void engine_set_playing(uint8_t on) {
    if (on == st.playing) return;
    st.playing = on;
    if (!on) {
        silence_all();
        strcpy(st.chord_text, "-");
    } else {
        // Resume; clear the silence sweep before starting the next chord.
        st.next_chord_ms = st.last_tick_ms + CHORD_RESTART_DELAY_MS;
    }
}

const engine_scene_t *engine_scene(uint8_t idx) {
    return &scenes[idx < ENGINE_NUM_SCENES ? idx : 0];
}
uint8_t engine_current_scene(void) { return st.scene; }
const char *engine_chord_text(void) { return st.chord_text; }
uint8_t engine_swell_pct(void) { return st.swell_pct; }
uint32_t engine_activity_count(void) { return st.activity; }
