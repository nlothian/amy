// ui.cpp
// LVGL user interface for the FNK0104B ambient synth.  See ui.h.
//
// 320x240 landscape, dark theme:
//
//   +------------------------------------------------------+
//   | AMY AMBIENT          IVm - F                    [||]  |   top bar
//   | [ Drift ][ Ethereal ][ Cavern ][ Dawn ]               |   scenes
//   |  Root:  [ C  v]     Dens  Brt  Space  Vol             |
//   |  Scale: [Dorian v]    |    |     |     |              |   controls
//   |  breath ▂▄▆           |    |     |     |              |
//   | pad B23 Orchestral... o                               |   status
//   +------------------------------------------------------+

#include <lvgl.h>
#include <stdio.h>

// Big font for the title/chord readout when the active lv_conf enables it
// (Freenove's preconfigured lvgl and extras/lv_conf.h both do); anything
// else falls back to the always-available default 14pt.
#if LV_FONT_MONTSERRAT_20
  #define UI_FONT_BIG (&lv_font_montserrat_20)
#else
  #define UI_FONT_BIG (&lv_font_montserrat_14)
#endif
#include "ambient_engine.h"
#include "ui.h"

static lv_obj_t *chord_label;
static lv_obj_t *play_btn;
static lv_obj_t *scene_matrix;
static lv_obj_t *breath_bar;
static lv_obj_t *activity_dot;
static lv_obj_t *status_label;

static const char *scene_map[ENGINE_NUM_SCENES + 1];  // btnmatrix map, NULL-terminated
static char root_options[64];
static char scale_options[96];

// ---------------------------------------------------------------------------
// Event handlers -> engine

static void scene_event_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    uint32_t id = lv_btnmatrix_get_selected_btn(obj);
    if (id == LV_BTNMATRIX_BTN_NONE) return;
    engine_set_scene((uint8_t)id);
}

static void play_event_cb(lv_event_t *e) {
    lv_obj_t *btn = lv_event_get_target(e);
    bool playing = lv_obj_has_state(btn, LV_STATE_CHECKED);
    engine_set_playing(playing);
    lv_label_set_text(lv_obj_get_child(btn, 0),
                      playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
}

static void root_event_cb(lv_event_t *e) {
    engine_set_root((uint8_t)lv_dropdown_get_selected(lv_event_get_target(e)));
}

static void scale_event_cb(lv_event_t *e) {
    engine_set_scale((uint8_t)lv_dropdown_get_selected(lv_event_get_target(e)));
}

typedef void (*ctl_fn)(uint8_t);
static void slider_event_cb(lv_event_t *e) {
    lv_obj_t *slider = lv_event_get_target(e);
    ctl_fn fn = (ctl_fn)lv_event_get_user_data(e);
    fn((uint8_t)lv_slider_get_value(slider));
}

// ---------------------------------------------------------------------------
// Periodic refresh: chord readout, breath bar, activity dot, status line.

static void refresh_timer_cb(lv_timer_t *t) {
    (void)t;
    lv_label_set_text(chord_label, engine_chord_text());
    lv_bar_set_value(breath_bar, engine_swell_pct(), LV_ANIM_ON);

    // The dot lights on new notes and fades back down between them.
    static uint32_t last_activity = 0;
    static uint8_t glow = 0;
    uint32_t a = engine_activity_count();
    if (a != last_activity) { last_activity = a; glow = 255; }
    else if (glow > 30) glow -= 30; else glow = 0;
    lv_obj_set_style_bg_opa(activity_dot, glow, 0);

    const engine_scene_t *sc = engine_scene(engine_current_scene());
    lv_label_set_text_fmt(status_label, "%s  ·  Juno %u / %u / %u",
                          sc->name, sc->pad_patch, sc->sparkle_patch, sc->bass_patch);
}

// ---------------------------------------------------------------------------

static lv_obj_t *make_slider(lv_obj_t *parent, int x, const char *name,
                             uint8_t value, ctl_fn fn) {
    lv_obj_t *s = lv_slider_create(parent);
    lv_obj_set_size(s, 14, 96);
    lv_obj_set_pos(s, x, 74);
    lv_slider_set_range(s, 0, 100);
    lv_slider_set_value(s, value, LV_ANIM_OFF);
    // Sliders drive continuous synth parameters; a bigger touch halo makes
    // the thin track usable on the 2.8" panel.
    lv_obj_set_ext_click_area(s, 14);
    lv_obj_add_event_cb(s, slider_event_cb, LV_EVENT_VALUE_CHANGED, (void *)fn);

    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, name);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(l, x - 12, 176);
    lv_obj_set_width(l, 40);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return s;
}

void ui_init(void) {
    lv_disp_t *disp = lv_disp_get_default();
    lv_theme_t *theme = lv_theme_default_init(
        disp, lv_color_hex(0x7a5cff), lv_color_hex(0x2ac9a8),
        true /* dark */, &lv_font_montserrat_14);
    lv_disp_set_theme(disp, theme);

    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0e0e16), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    // --- Top bar ---------------------------------------------------------
    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "AMY AMBIENT");
    lv_obj_set_style_text_font(title, UI_FONT_BIG, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xb8a8ff), 0);
    lv_obj_set_pos(title, 8, 6);

    chord_label = lv_label_create(scr);
    lv_label_set_text(chord_label, "-");
    lv_obj_set_style_text_font(chord_label, UI_FONT_BIG, 0);
    lv_obj_set_style_text_color(chord_label, lv_color_hex(0xffffff), 0);
    lv_obj_set_pos(chord_label, 170, 6);

    play_btn = lv_btn_create(scr);
    lv_obj_add_flag(play_btn, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_add_state(play_btn, LV_STATE_CHECKED);  // engine starts playing
    lv_obj_set_size(play_btn, 44, 26);
    lv_obj_set_pos(play_btn, 268, 3);
    lv_obj_t *play_lbl = lv_label_create(play_btn);
    lv_label_set_text(play_lbl, LV_SYMBOL_PAUSE);
    lv_obj_center(play_lbl);
    lv_obj_add_event_cb(play_btn, play_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // --- Scene selector --------------------------------------------------
    for (int i = 0; i < ENGINE_NUM_SCENES; ++i)
        scene_map[i] = engine_scene(i)->name;
    scene_map[ENGINE_NUM_SCENES] = "";

    scene_matrix = lv_btnmatrix_create(scr);
    lv_btnmatrix_set_map(scene_matrix, scene_map);
    lv_btnmatrix_set_btn_ctrl_all(scene_matrix, LV_BTNMATRIX_CTRL_CHECKABLE);
    lv_btnmatrix_set_one_checked(scene_matrix, true);
    lv_btnmatrix_set_btn_ctrl(scene_matrix, 0, LV_BTNMATRIX_CTRL_CHECKED);
    lv_obj_set_size(scene_matrix, 304, 34);
    lv_obj_set_pos(scene_matrix, 8, 32);
    lv_obj_set_style_pad_all(scene_matrix, 2, 0);
    lv_obj_set_style_pad_gap(scene_matrix, 4, 0);
    lv_obj_set_style_text_font(scene_matrix, &lv_font_montserrat_14, LV_PART_ITEMS);
    lv_obj_add_event_cb(scene_matrix, scene_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // --- Left column: key ------------------------------------------------
    lv_obj_t *root_lbl = lv_label_create(scr);
    lv_label_set_text(root_lbl, "Root");
    lv_obj_set_style_text_font(root_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(root_lbl, 8, 78);

    char *p = root_options;
    for (int i = 0; i < ENGINE_NUM_ROOTS; ++i)
        p += sprintf(p, "%s%s", engine_root_names[i],
                     i < ENGINE_NUM_ROOTS - 1 ? "\n" : "");
    lv_obj_t *root_dd = lv_dropdown_create(scr);
    lv_dropdown_set_options(root_dd, root_options);
    lv_obj_set_size(root_dd, 64, 30);
    lv_obj_set_pos(root_dd, 46, 72);
    lv_obj_add_event_cb(root_dd, root_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *scale_lbl = lv_label_create(scr);
    lv_label_set_text(scale_lbl, "Scale");
    lv_obj_set_style_text_font(scale_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(scale_lbl, 8, 118);

    p = scale_options;
    for (int i = 0; i < ENGINE_NUM_SCALES; ++i)
        p += sprintf(p, "%s%s", engine_scale_names[i],
                     i < ENGINE_NUM_SCALES - 1 ? "\n" : "");
    lv_obj_t *scale_dd = lv_dropdown_create(scr);
    lv_dropdown_set_options(scale_dd, scale_options);
    lv_obj_set_size(scale_dd, 102, 30);
    lv_obj_set_pos(scale_dd, 8, 136);
    lv_obj_add_event_cb(scale_dd, scale_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // Breath bar: shows the slow filter swell "breathing".
    breath_bar = lv_bar_create(scr);
    lv_obj_set_size(breath_bar, 102, 8);
    lv_obj_set_pos(breath_bar, 8, 186);
    lv_bar_set_range(breath_bar, 0, 100);
    lv_obj_set_style_bg_color(breath_bar, lv_color_hex(0x2ac9a8), LV_PART_INDICATOR);

    // --- Right: the four macro sliders -----------------------------------
    make_slider(scr, 142, "Dens",  50, engine_set_density);
    make_slider(scr, 194, "Brt",   55, engine_set_brightness);
    make_slider(scr, 246, "Space", 60, engine_set_space);
    make_slider(scr, 298, "Vol",   65, engine_set_volume);

    // --- Bottom status ----------------------------------------------------
    status_label = lv_label_create(scr);
    lv_label_set_text(status_label, "");
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(status_label, lv_color_hex(0x707088), 0);
    lv_obj_set_pos(status_label, 8, 222);
    lv_obj_set_width(status_label, 280);
    lv_label_set_long_mode(status_label, LV_LABEL_LONG_DOT);

    activity_dot = lv_obj_create(scr);
    lv_obj_set_size(activity_dot, 10, 10);
    lv_obj_set_pos(activity_dot, 300, 224);
    lv_obj_set_style_radius(activity_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(activity_dot, lv_color_hex(0xffd060), 0);
    lv_obj_set_style_border_width(activity_dot, 0, 0);
    lv_obj_set_style_bg_opa(activity_dot, 0, 0);
    lv_obj_clear_flag(activity_dot, LV_OBJ_FLAG_SCROLLABLE);

    lv_timer_create(refresh_timer_cb, 400, NULL);
}
