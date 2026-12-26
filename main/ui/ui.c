// SPDX-License-Identifier: Apache-2.0
#include "ui.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

LV_FONT_DECLARE(num_230) LV_FONT_DECLARE(num_170) LV_FONT_DECLARE(num_120)
LV_FONT_DECLARE(num_88) LV_FONT_DECLARE(num_60) LV_FONT_DECLARE(txt_24) LV_FONT_DECLARE(txt_30)

#define W 450
#define H 600
#define BAR 46            // Statuszeile
#define DOTS 34           // Seitenpunkte
#define BODY (H - BAR - DOTS)

#define C_BG lv_color_black()
#define C_TEXT lv_color_white()
#define C_DIM lv_color_hex(0xB4BAC2)
#define C_LINE lv_color_hex(0x30353C)
#define C_PANEL lv_color_hex(0x1B1F25)
#define C_ACC lv_color_hex(0x35C2F0)
#define C_OK lv_color_hex(0x4CD07D)
#define C_WARN lv_color_hex(0xFFB020)
#define C_BAD lv_color_hex(0xFF5A4F)

typedef struct { int16_t x, y, w, h; } rect_t;
typedef struct { lv_obj_t *box, *label, *unit, *value, *bar; field_t f; char last[24]; } slot_t;

static config_t cfg;
static ui_ops_t ops;
static model_t model;
static slot_t slots[MAX_PAGES][MAX_SLOTS];
static lv_obj_t *tv, *dots, *b_clock, *b_link, *b_batt, *sheet, *toast;
static lv_obj_t *s_link, *s_pair, *s_demo, *s_bright, *s_reset;
static int cur;
static int ed_page, ed_slot, ed_tab;

static void build_pages(int show);
static void sheet_build(void);

static void rects(uint8_t l, rect_t *r)
{
    const int h2 = BODY / 2, h3 = BODY / 3, w2 = W / 2;
    switch (l) {
    case L_1: r[0] = (rect_t){0, 0, W, BODY}; break;
    case L_2: for (int i = 0; i < 2; i++) r[i] = (rect_t){0, i * h2, W, h2}; break;
    case L_3: for (int i = 0; i < 3; i++) r[i] = (rect_t){0, i * h3, W, h3}; break;
    case L_1_2:
        r[0] = (rect_t){0, 0, W, 320};
        for (int i = 0; i < 2; i++) r[1 + i] = (rect_t){i * w2, 320, w2, BODY - 320};
        break;
    case L_1_4:
        r[0] = (rect_t){0, 0, W, 216};
        for (int i = 0; i < 4; i++) r[1 + i] = (rect_t){(i % 2) * w2, 216 + (i / 2) * 152, w2, 152};
        break;
    case L_4: for (int i = 0; i < 4; i++) r[i] = (rect_t){(i % 2) * w2, (i / 2) * h2, w2, h2}; break;
    default: for (int i = 0; i < 6; i++) r[i] = (rect_t){(i % 2) * w2, (i / 2) * h3, w2, h3}; break;
    }
}

static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *text(lv_obj_t *parent, const lv_font_t *f, lv_color_t c, const char *s)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_label_set_text(l, s);
    return l;
}

static lv_obj_t *button(lv_obj_t *parent, const char *s, int w, int h, lv_event_cb_t cb, void *ud)
{
    lv_obj_t *b = box(parent, 0, 0, w, h);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b, C_PANEL, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, C_LINE, LV_STATE_PRESSED);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_t *l = text(b, &txt_30, C_TEXT, s);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    return b;
}

static void btn_text(lv_obj_t *b, const char *s)
{
    lv_obj_t *l = lv_obj_get_child(b, 0);
    if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s);
}

static void commit(void) { ops.save(&cfg); }

// ---------- Werte ----------
static bool font_has(const lv_font_t *f, const char *s)
{
    lv_font_glyph_dsc_t g;
    while (*s) {                    // UTF-8, 1 bis 3 Byte je Zeichen
        uint32_t c = (uint8_t)*s++;
        int more = c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) c &= more == 2 ? 0x0F : 0x1F;
        while (more-- && *s) c = c << 6 | ((uint8_t)*s++ & 0x3F);
        if (!lv_font_get_glyph_dsc(f, &g, c, 0) || g.is_placeholder) return false;
    }
    return true;
}

static const lv_font_t *fit(const char *s, int w, int h)
{
    static const lv_font_t *const fonts[] = {&num_230, &num_170, &num_120, &num_88, &num_60, &txt_30};
    for (int i = 0; i < 6; i++) {
        lv_point_t sz;
        if (!font_has(fonts[i], s)) continue;
        lv_text_get_size(&sz, s, fonts[i], 0, 0, LV_COORD_MAX, 0);
        // Ziffern sind nur ca. 70 % der Schriftgroesse hoch
        static const uint8_t px[] = {165, 122, 86, 64, 44, 24};
        if (sz.x <= w && px[i] <= h) return fonts[i];
    }
    return &txt_24;
}

static const char *sample(field_t f, const char *now)
{
    // Die Schriftgroesse richtet sich nach dem breitesten ueblichen Wert,
    // damit sie waehrend der Fahrt nicht springt.
    switch (f) {
    case F_SPEED: case F_AVG_SPEED: case F_MAX_SPEED: return "88,8";
    case F_TRIP_DIST: return "888,8";
    case F_SOC: case F_DISP_BATT: case F_POWER: case F_AVG_POWER: case F_CADENCE: case F_AVG_CADENCE: return "888";
    case F_CLOCK: case F_TRIP_TIME: return "88:88";
    case F_ODO: return "88888";
    case F_DATE: return T("88.88.", "88 Mmm");
    default: return now;
    }
}

static void slot_refresh(slot_t *s, int w, int h)
{
    char v[24];
    field_text(s->f, &model, v, sizeof v);
    const char *u = field_unit(s->f, &model);
    if (strcmp(lv_label_get_text(s->unit), u)) lv_label_set_text(s->unit, u);
    if (!strcmp(v, s->last)) return;
    snprintf(s->last, sizeof s->last, "%s", v);
    const char *ref = sample(s->f, v);
    const lv_font_t *f = fit(strlen(v) > strlen(ref) && strcmp(v, "–") ? v : ref, w - 24, h - 70);
    if (!font_has(f, v)) f = &txt_30;
    lv_obj_set_style_text_font(s->value, f, 0);
    lv_label_set_text(s->value, v);
    lv_obj_align(s->value, LV_ALIGN_CENTER, 0, 14);
    if (s->bar) {
        int pct = s->f == F_SOC ? ((model.live.have & LDI_SOC) ? (int)model.live.soc : 0) : model.disp_batt;
        if (pct < 0) pct = 0;
        lv_obj_set_width(s->bar, (w - 32) * pct / 100);
        lv_obj_set_style_bg_color(s->bar, pct <= 10 ? C_BAD : pct <= 25 ? C_WARN : C_OK, 0);
    }
}

static void slot_long(lv_event_t *e)
{
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    ed_page = id / MAX_SLOTS;
    ed_slot = id % MAX_SLOTS;
    ed_tab = 0;
    lv_indev_wait_release(lv_indev_active());
    sheet_build();
}

// ---------- Einstellungen ----------
static void row_label(lv_obj_t *p, const char *s)
{
    lv_obj_t *l = text(p, &txt_24, C_DIM, s);
    lv_obj_set_width(l, W - 40);
    lv_obj_set_style_pad_top(l, 10, 0);
}

static lv_obj_t *toggle_row(lv_obj_t *p, const char *s, bool on, lv_event_cb_t cb)
{
    lv_obj_t *r = box(p, 0, 0, W - 40, 62);
    lv_obj_t *l = text(r, &txt_30, C_TEXT, s);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *sw = lv_switch_create(r);
    lv_obj_set_size(sw, 84, 46);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(sw, C_LINE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, C_ACC, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_ext_click_area(sw, 10);
    if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, NULL);
    return sw;
}

static bool confirm(lv_event_t *e);
static bool checked(lv_event_t *e) { return lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED); }

static void bright_state(void)
{
    if (cfg.auto_brightness) lv_obj_add_state(s_bright, LV_STATE_DISABLED);
    else lv_obj_remove_state(s_bright, LV_STATE_DISABLED);
    lv_obj_set_style_opa(s_bright, cfg.auto_brightness ? LV_OPA_40 : LV_OPA_COVER, 0);
}
static void on_auto(lv_event_t *e) { cfg.auto_brightness = checked(e); bright_state(); commit(); }
static void on_bright(lv_event_t *e)
{
    (void)e;
    cfg.brightness = lv_slider_get_value(s_bright);
    commit();
}
static void on_flip(lv_event_t *e) { cfg.flip = checked(e); commit(); lv_obj_invalidate(lv_screen_active()); }
static void on_demo(lv_event_t *e) { ops.set_demo(checked(e)); }
static void on_pair(lv_event_t *e) { (void)e; ops.start_pairing(); ui_message(T("Bereit zum Koppeln (5 Minuten)", "Ready to pair (5 minutes)")); }
static void on_forget(lv_event_t *e) { if (confirm(e)) { ops.forget_bikes(); ui_message(T("Alle Kopplungen gelöscht", "All pairings deleted")); } }
static void on_off(lv_event_t *e) { (void)e; ops.power_off(); }
static const uint8_t off_steps[] = {5, 10, 30, 0};
static void off_text(char *s, size_t n)
{
    if (cfg.auto_off_min) snprintf(s, n, T("Ohne Rad aus nach: %d min", "Off without bike: %d min"), cfg.auto_off_min);
    else snprintf(s, n, T("Ohne Rad aus nach: nie", "Off without bike: never"));
}
static void on_autooff(lv_event_t *e)
{
    int i = 0;
    while (i < 3 && off_steps[i] != cfg.auto_off_min) i++;
    cfg.auto_off_min = off_steps[(i + 1) % 4];
    char s[40];
    off_text(s, sizeof s);
    btn_text(lv_event_get_target_obj(e), s);
    commit();
}

// Zweites Antippen innerhalb von 3 s bestaetigt.
static lv_obj_t *armed;
static lv_timer_t *arm_timer;
static char armed_text[40];
static void disarm(void)
{
    if (armed) btn_text(armed, armed_text);
    armed = NULL;
    if (arm_timer) { lv_timer_delete(arm_timer); arm_timer = NULL; }
}
static void disarm_cb(lv_timer_t *t) { (void)t; disarm(); }
static bool confirm(lv_event_t *e)
{
    lv_obj_t *b = lv_event_get_target_obj(e);
    if (armed == b) { disarm(); return true; }
    disarm();
    armed = b;
    snprintf(armed_text, sizeof armed_text, "%s", lv_label_get_text(lv_obj_get_child(b, 0)));
    btn_text(b, T("Nochmal tippen", "Tap again"));
    arm_timer = lv_timer_create(disarm_cb, 3000, NULL);
    return false;
}
static void on_reset(lv_event_t *e) { if (confirm(e)) { ops.reset_trip(); ui_message(T("Tour zurückgesetzt", "Trip reset")); } }
static void on_new_page(lv_event_t *e)
{
    (void)e;
    if (!config_add_page(&cfg, cfg.page_count - 1)) { ui_message(T("Höchstens 8 Seiten", "8 pages at most")); return; }
    commit();
    build_pages(cfg.page_count - 1);
    ui_message(T("Feld gedrückt halten zum Ändern", "Hold a field to change it"));
}

static uint8_t zone;
static void zone_text(char *s, size_t n) { snprintf(s, n, "%s: %s", T("Zeitzone", "Time zone"), zones[zone].name[app_lang]); }
static void on_zone(lv_event_t *e)
{
    zone = (zone + 1) % zone_count;
    char s[48];
    zone_text(s, sizeof s);
    btn_text(lv_event_get_target_obj(e), s);
    ops.set_locale(app_lang, zone);
}
static void on_lang(lv_event_t *e)
{
    (void)e;
    app_lang = (app_lang + 1) % LANG_COUNT;
    ops.set_locale(app_lang, zone);
    build_pages(cfg.page_count);        // bleibt auf der Einstellungsseite
}

static void build_settings(lv_obj_t *t)
{
    lv_obj_t *c = box(t, 0, 0, W, BODY);
    lv_obj_add_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(c, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(c, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(c, 20, 0);
    lv_obj_set_style_pad_top(c, 6, 0);
    lv_obj_set_style_pad_row(c, 10, 0);

    row_label(c, T("Tour", "Trip"));
    s_reset = button(c, T("Tour zurücksetzen", "Reset trip"), W - 40, 66, on_reset, NULL);
    row_label(c, T("Seiten", "Pages"));
    button(c, T("Neue Seite", "New page"), W - 40, 66, on_new_page, NULL);
    row_label(c, T("Rad", "Bike"));
    s_link = text(c, &txt_24, C_TEXT, "");
    lv_obj_set_width(s_link, W - 40);
    s_pair = button(c, T("Rad koppeln", "Pair bike"), W - 40, 66, on_pair, NULL);
    button(c, T("Kopplungen löschen", "Delete pairings"), W - 40, 66, on_forget, NULL);
    row_label(c, T("Anzeige", "Screen"));
    toggle_row(c, T("Helligkeit automatisch", "Auto brightness"), cfg.auto_brightness, on_auto);
    lv_obj_t *r = box(c, 0, 0, W - 40, 50);
    s_bright = lv_slider_create(r);
    lv_obj_remove_flag(s_bright, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
    lv_obj_set_size(s_bright, W - 90, 16);
    lv_obj_center(s_bright);
    lv_obj_set_ext_click_area(s_bright, 18);
    lv_slider_set_range(s_bright, 5, 100);
    lv_slider_set_value(s_bright, cfg.brightness, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_bright, C_LINE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_bright, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_bright, C_ACC, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_bright, C_TEXT, LV_PART_KNOB);
    lv_obj_set_style_pad_all(s_bright, 12, LV_PART_KNOB);
    lv_obj_add_event_cb(s_bright, on_bright, LV_EVENT_VALUE_CHANGED, NULL);
    bright_state();
    toggle_row(c, T("Bild um 180° drehen", "Rotate by 180°"), cfg.flip, on_flip);
    s_demo = toggle_row(c, T("Demo ohne Rad", "Demo without bike"), model.demo, on_demo);
    row_label(c, T("Strom", "Power"));
    char s[40];
    off_text(s, sizeof s);
    button(c, s, W - 40, 66, on_autooff, NULL);
    button(c, T("Ausschalten", "Power off"), W - 40, 66, on_off, NULL);
    row_label(c, T("Sprache und Zeit", "Language and time"));
    button(c, T("Switch to English", "Auf Deutsch umstellen"), W - 40, 66, on_lang, NULL);
    char z[48];
    zone_text(z, sizeof z);
    button(c, z, W - 40, 66, on_zone, NULL);
}

// ---------- Bearbeiten ----------
static void sheet_close(void)
{
    disarm();
    if (sheet) { lv_obj_delete_async(sheet); sheet = NULL; }
}
static void on_close(lv_event_t *e) { (void)e; sheet_close(); }
static void on_tab(lv_event_t *e) { ed_tab = (int)(intptr_t)lv_event_get_user_data(e); sheet_build(); }
static void on_field(lv_event_t *e)
{
    cfg.page[ed_page].field[ed_slot] = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    commit();
    sheet_close();
    build_pages(ed_page);
}
static void on_layout(lv_event_t *e)
{
    page_t *p = &cfg.page[ed_page];
    p->layout = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    if (ed_slot >= layout_slots(p->layout)) ed_slot = 0;
    commit();
    build_pages(ed_page);
    sheet_build();
}
static void on_move(lv_event_t *e)
{
    int dir = (int)(intptr_t)lv_event_get_user_data(e);
    if (!config_move_page(&cfg, ed_page, dir)) return;
    ed_page += dir;
    commit();
    build_pages(ed_page);
    sheet_build();
}
static void on_insert(lv_event_t *e)
{
    (void)e;
    if (!config_add_page(&cfg, ed_page)) { ui_message(T("Höchstens 8 Seiten", "8 pages at most")); return; }
    commit();
    sheet_close();
    build_pages(ed_page + 1);
}
static void on_delete(lv_event_t *e)
{
    if (cfg.page_count <= 1) { ui_message(T("Die letzte Seite bleibt", "The last page stays")); return; }
    if (!confirm(e)) return;
    config_delete_page(&cfg, ed_page);
    commit();
    sheet_close();
    build_pages(ed_page < cfg.page_count ? ed_page : cfg.page_count - 1);
}

static void sheet_build(void)
{
    sheet_close();
    sheet = box(lv_layer_top(), 0, 0, W, H);
    lv_obj_add_flag(sheet, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(sheet, C_BG, 0);
    lv_obj_set_style_bg_opa(sheet, LV_OPA_COVER, 0);

    char s[40];
    snprintf(s, sizeof s, T("Seite %d, Feld %d", "Page %d, field %d"), ed_page + 1, ed_slot + 1);
    lv_obj_t *t = text(sheet, &txt_30, C_TEXT, s);
    lv_obj_set_pos(t, 20, 18);
    lv_obj_t *x = button(sheet, T("Fertig", "Done"), 118, 54, on_close, NULL);
    lv_obj_set_pos(x, W - 134, 8);
    const char *const tabs[] = {T("Feld", "Field"), T("Seite", "Page")};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *b = button(sheet, tabs[i], 201, 58, on_tab, (void *)(intptr_t)i);
        lv_obj_set_pos(b, 20 + i * 209, 74);
        if (i == ed_tab) {
            lv_obj_set_style_bg_color(b, C_ACC, 0);
            lv_obj_set_style_text_color(lv_obj_get_child(b, 0), C_BG, 0);
        }
    }

    lv_obj_t *c = box(sheet, 0, 142, W, H - 142);
    lv_obj_add_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(c, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(c, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_bg_color(c, C_DIM, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(c, 5, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_all(c, 20, 0);
    lv_obj_set_style_pad_top(c, 6, 0);
    const page_t *p = &cfg.page[ed_page];

    if (ed_tab == 0) {
        lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(c, 8, 0);
        lv_obj_t *active = NULL;
        for (int i = 1; i <= F_COUNT; i++) {
            int f = i % F_COUNT;            // "Leer" ans Ende
            lv_obj_t *b = button(c, field_name(f), W - 40, 62, on_field, (void *)(intptr_t)f);
            lv_obj_align(lv_obj_get_child(b, 0), LV_ALIGN_LEFT_MID, 18, 0);
            if (f == p->field[ed_slot]) {
                lv_obj_set_style_border_color(b, C_ACC, 0);
                lv_obj_set_style_border_width(b, 3, 0);
                active = b;
            }
        }
        lv_obj_update_layout(c);
        if (active) lv_obj_scroll_to_view(active, LV_ANIM_OFF);
        return;
    }

    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(c, 10, 0);
    lv_obj_set_style_pad_column(c, 8, 0);
    static const uint8_t order[L_COUNT] = {L_1, L_2, L_3, L_1_2, L_4, L_1_4, L_6};
    for (int i = 0; i < L_COUNT; i++) {
        uint8_t l = order[i];
        lv_obj_t *b = button(c, "", 96, 124, on_layout, (void *)(intptr_t)l);
        if (l == p->layout) {
            lv_obj_set_style_border_color(b, C_ACC, 0);
            lv_obj_set_style_border_width(b, 3, 0);
        }
        rect_t r[MAX_SLOTS];
        rects(l, r);
        for (int k = 0; k < layout_slots(l); k++) {
            lv_obj_t *q = box(b, 11 + r[k].x * 74 / W + 1, 15 + r[k].y * 92 / BODY + 1,
                              r[k].w * 74 / W - 3, r[k].h * 92 / BODY - 3);
            lv_obj_set_style_bg_color(q, l == p->layout ? C_ACC : C_DIM, 0);
            lv_obj_set_style_bg_opa(q, LV_OPA_COVER, 0);
            lv_obj_set_style_radius(q, 3, 0);
            lv_obj_remove_flag(q, LV_OBJ_FLAG_CLICKABLE);
        }
    }
    lv_obj_t *b = button(c, T("Nach vorn", "Move left"), 201, 64, on_move, (void *)(intptr_t)-1);
    if (ed_page == 0) lv_obj_set_style_opa(b, LV_OPA_40, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
    b = button(c, T("Nach hinten", "Move right"), 201, 64, on_move, (void *)(intptr_t)1);
    if (ed_page == cfg.page_count - 1) lv_obj_set_style_opa(b, LV_OPA_40, 0);
    button(c, T("Neue Seite", "New page"), 201, 64, on_insert, NULL);
    button(c, T("Löschen", "Delete"), 201, 64, on_delete, NULL);
}

// ---------- Seiten ----------
static void show_dots(void)
{
    uint32_t n = lv_obj_get_child_count(dots);
    for (uint32_t i = 0; i < n; i++)
        lv_obj_set_style_bg_color(lv_obj_get_child(dots, i), (int)i == cur ? C_TEXT : lv_color_hex(0x555C66), 0);
}

static void on_page(lv_event_t *e)
{
    (void)e;
    cur = lv_obj_get_index(lv_tileview_get_tile_active(tv));
    show_dots();
}

static void build_pages(int show)
{
    disarm();
    if (tv) lv_obj_delete_async(tv);
    lv_obj_t *scr = lv_screen_active();
    tv = lv_tileview_create(scr);
    lv_obj_set_pos(tv, 0, BAR);
    lv_obj_set_size(tv, W, BODY);
    lv_obj_set_style_bg_color(tv, C_BG, 0);
    lv_obj_set_scrollbar_mode(tv, LV_SCROLLBAR_MODE_OFF);
    memset(slots, 0, sizeof slots);
    for (int p = 0; p < cfg.page_count; p++) {
        lv_obj_t *t = lv_tileview_add_tile(tv, p, 0, LV_DIR_HOR);
        rect_t r[MAX_SLOTS];
        rects(cfg.page[p].layout, r);
        for (int i = 0; i < layout_slots(cfg.page[p].layout); i++) {
            slot_t *s = &slots[p][i];
            s->f = cfg.page[p].field[i];
            s->box = box(t, r[i].x, r[i].y, r[i].w, r[i].h);
            lv_obj_add_flag(s->box, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_bg_color(s->box, C_PANEL, LV_STATE_PRESSED);
            lv_obj_set_style_bg_opa(s->box, LV_OPA_COVER, LV_STATE_PRESSED);
            lv_obj_set_style_border_color(s->box, C_LINE, 0);
            lv_obj_set_style_border_width(s->box, 2, 0);
            lv_obj_set_style_border_side(s->box, (r[i].y ? LV_BORDER_SIDE_TOP : 0) | (r[i].x ? LV_BORDER_SIDE_LEFT : 0), 0);
            lv_obj_add_event_cb(s->box, slot_long, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)(p * MAX_SLOTS + i));
            s->label = text(s->box, &txt_24, C_DIM, field_label(s->f));
            lv_obj_align(s->label, LV_ALIGN_TOP_LEFT, 16, 10);
            s->unit = text(s->box, &txt_24, C_DIM, field_unit(s->f, &model));
            lv_obj_align(s->unit, LV_ALIGN_TOP_RIGHT, -16, 10);
            s->value = text(s->box, &txt_30, C_TEXT, "");
            if (s->f == F_SOC || s->f == F_DISP_BATT) {
                s->bar = box(s->box, 16, r[i].h - 16, 0, 8);
                lv_obj_set_style_bg_opa(s->bar, LV_OPA_COVER, 0);
                lv_obj_set_style_radius(s->bar, 4, 0);
            }
            s->last[0] = 1;                 // erzwingt das erste Zeichnen
            slot_refresh(s, r[i].w, r[i].h);
        }
    }
    build_settings(lv_tileview_add_tile(tv, cfg.page_count, 0, LV_DIR_HOR));
    lv_obj_clean(dots);
    for (int i = 0; i <= cfg.page_count; i++) {
        lv_obj_t *d = box(dots, 0, 0, 12, 12);
        lv_obj_set_style_radius(d, i == cfg.page_count ? 3 : 6, 0);   // Einstellungen: eckig
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    }
    lv_obj_update_layout(tv);
    lv_tileview_set_tile_by_index(tv, show, 0, LV_ANIM_OFF);
    lv_obj_add_event_cb(tv, on_page, LV_EVENT_VALUE_CHANGED, NULL);
    cur = show;
    show_dots();
    ui_update(&model);
}

static void set(lv_obj_t *l, const char *s) { if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s); }

void ui_update(const model_t *m)
{
    if (m != &model) model = *m;
    char s[48];
    field_text(F_CLOCK, &model, s, sizeof s);
    set(b_clock, s);
    const char *const names[] = {T("Nicht gekoppelt", "Not paired"), T("Warte auf Kopplung", "Ready to pair"), T("Suche Rad", "Searching"),
                                 T("Verbinde", "Connecting"), T("Verbunden", "Connected")};
    set(b_link, model.demo ? "Demo" : names[model.link]);
    lv_obj_set_style_text_color(b_link, model.demo ? C_WARN : model.link == LINK_OK ? C_OK : C_DIM, 0);
    if (model.disp_batt >= 0) snprintf(s, sizeof s, "%d %%", model.disp_batt); else snprintf(s, sizeof s, "–");
    set(b_batt, s);
    lv_obj_set_style_text_color(b_batt, model.disp_batt >= 0 && model.disp_batt <= 15 ? C_BAD : C_DIM, 0);
    for (int p = 0; p < cfg.page_count; p++) {
        rect_t r[MAX_SLOTS];
        rects(cfg.page[p].layout, r);
        for (int i = 0; i < layout_slots(cfg.page[p].layout); i++) slot_refresh(&slots[p][i], r[i].w, r[i].h);
    }
    set(s_link, model.link == LINK_PAIRING ? T("Jetzt in der eBike Flow App in den Einstellungen des Rads unter Komponenten "
                "ein neues Gerät hinzufügen und Zubehör wählen.",
                "Now open your bike's settings in the eBike Flow app, go to Components, add a new device and choose Accessories.")
        : model.link == LINK_OK ? T("Verbunden.", "Connected.")
        : model.bonded ? T("Gekoppelt. Das Display verbindet sich, sobald das Rad an ist.", "Paired. The display connects as soon as the bike is on.")
        : T("Noch kein Rad gekoppelt.", "No bike paired yet."));
    if (model.demo != lv_obj_has_state(s_demo, LV_STATE_CHECKED)) {
        if (model.demo) lv_obj_add_state(s_demo, LV_STATE_CHECKED); else lv_obj_remove_state(s_demo, LV_STATE_CHECKED);
    }
}

void ui_next_page(void)
{
    if (sheet) { sheet_close(); return; }
    lv_tileview_set_tile_by_index(tv, (cur + 1) % (cfg.page_count + 1), 0, LV_ANIM_ON);
}

static void toast_gone(lv_timer_t *t) { (void)t; lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN); }
void ui_message(const char *s)
{
    static lv_timer_t *timer;
    lv_label_set_text(lv_obj_get_child(toast, 0), s);
    lv_obj_remove_flag(toast, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(toast);
    if (!timer) timer = lv_timer_create(toast_gone, 2500, NULL);
    lv_timer_set_repeat_count(timer, -1);
    lv_timer_reset(timer);
}

void ui_init(const config_t *c, const ui_ops_t *o, uint8_t zone_index)
{
    zone = zone_index < zone_count ? zone_index : 0;
    cfg = *c;
    ops = *o;
    model.disp_batt = -1;
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, C_BG, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    b_clock = text(scr, &txt_24, C_DIM, "");
    lv_obj_align(b_clock, LV_ALIGN_TOP_LEFT, 16, 10);
    b_link = text(scr, &txt_24, C_DIM, "");
    lv_obj_align(b_link, LV_ALIGN_TOP_MID, 0, 10);
    b_batt = text(scr, &txt_24, C_DIM, "");
    lv_obj_align(b_batt, LV_ALIGN_TOP_RIGHT, -16, 10);
    dots = box(scr, 0, H - DOTS, W, DOTS);
    lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(dots, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(dots, 14, 0);
    toast = box(lv_layer_top(), 0, 0, W - 40, 66);
    lv_obj_align(toast, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_style_bg_color(toast, C_TEXT, 0);
    lv_obj_set_style_bg_opa(toast, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(toast, 12, 0);
    lv_obj_center(text(toast, &txt_24, C_BG, ""));
    lv_obj_add_flag(toast, LV_OBJ_FLAG_HIDDEN);
    build_pages(0);
}
