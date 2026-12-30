/*
 * cic-mini-view — Authentic BMW CIC Mini View (R06)
 * Borderless hairline BMW config rows, direct medallion-to-row #E84210 connector,
 * open 2x2 hairline crosshair grid on View 1, default Multimedia (Champagne) theme.
 */
#include "cic_oem_ui.h"
#include <math.h>

#define METRIC_COUNT 8
static const char *const METRIC_NAMES[METRIC_COUNT] = {
    "Temp. Eau", "Temp. Huile", "Turbo Boost", "Puissance",
    "Couple", "Regime RPM", "Batterie", "Vitesse"
};

typedef struct MiniCfg { uint32_t magic; int enabled, slot1, slot2; } MiniCfg;

static CicOemShell g_sh;
static MiniCfg g_cfg;
static int g_visible = 0, g_opened = 0;
static int g_view = 0, g_tb_idx = 0, g_sel_row = 0;
static int g_options_open = 0, g_opt_idx = 0;
static int g_theme_idx = CIC_DEFAULT_THEME, g_night_mode = 0, g_sim_mode = 1;
static uint32_t g_sim_ms = 3200, g_notice_accum = 0, g_ui_accum = 0;
static int g_cool = 90, g_oil = 97, g_turbo_mbar = 850, g_pwr = 195, g_trq = 390, g_rpm = 3850, g_batt_mv = 14200, g_spd = 112;

static lv_obj_t *w_view0, *w_view1;
static lv_obj_t *w_preview_bar, *w_preview_lbl;
static lv_obj_t *w_cfg_row[3], *w_cfg_k[3], *w_cfg_v[3];
static lv_obj_t *w_cross_h, *w_cross_v, *w_card_k[4], *w_card_v[4];

static void save_cfg(void) { g_cfg.magic = 0x4D494E31u; cfw_file_write(CFW_DATA, "miniview.cfg", &g_cfg, (uint32_t)sizeof(g_cfg)); }
static void load_cfg(void)
{
    MiniCfg tmp;
    long n = cfw_file_read(CFW_DATA, "miniview.cfg", 0, &tmp, (uint32_t)sizeof(tmp));
    if (n == (long)sizeof(tmp) && tmp.magic == 0x4D494E31u) {
        g_cfg = tmp; g_cfg.slot1 = cic_clamp(g_cfg.slot1, 0, METRIC_COUNT - 1); g_cfg.slot2 = cic_clamp(g_cfg.slot2, 0, METRIC_COUNT - 1);
    } else { g_cfg.magic = 0x4D494E31u; g_cfg.enabled = 1; g_cfg.slot1 = 0; g_cfg.slot2 = 1; }
}

static void fmt_metric(int id, char *out, size_t cap, int short_mode)
{
    int tc = g_turbo_mbar / 10, ta = tc < 0 ? -tc : tc, bd = g_batt_mv / 100;
    switch (id) {
    case 0: snprintf(out, cap, "%s%d C", short_mode ? "LDR " : "", g_cool); break;
    case 1: snprintf(out, cap, "%s%d C", short_mode ? "HUILE " : "", g_oil); break;
    case 2: snprintf(out, cap, "%s%s%d.%02d bar", short_mode ? "TB " : "", tc < 0 ? "-" : "+", ta / 100, ta % 100); break;
    case 3: snprintf(out, cap, "%s%d ch", short_mode ? "P " : "", g_pwr); break;
    case 4: snprintf(out, cap, "%s%d Nm", short_mode ? "C " : "", g_trq); break;
    case 5: snprintf(out, cap, "%s%d tr/m", short_mode ? "RPM " : "", g_rpm); break;
    case 6: snprintf(out, cap, "%s%d.%d V", short_mode ? "BAT " : "", bd / 10, bd % 10); break;
    default: snprintf(out, cap, "%s%d km/h", short_mode ? "V " : "", g_spd); break;
    }
}

static void push_notice(void)
{
    char a[28], b[28], line[64];
    if (!g_cfg.enabled) { cfw_hmi_notice("", CICFW_NOTICE_FIXED, 0); return; }
    fmt_metric(g_cfg.slot1, a, sizeof a, 1); fmt_metric(g_cfg.slot2, b, sizeof b, 1);
    snprintf(line, sizeof line, "%s  |  %s", a, b);
    cfw_hmi_notice(line, CICFW_NOTICE_FIXED, 0);
}

static void step_sim(uint32_t dt_ms)
{
    double t; g_sim_ms += dt_ms; t = (double)g_sim_ms * 0.001;
    g_rpm = cic_clamp((int)(2800.0 + 2000.0 * (0.5 + 0.5 * sin(t * 0.55))), 800, 6200);
    g_turbo_mbar = cic_clamp((int)(650.0 + 1150.0 * sin(t * 0.55)), -250, 1950);
    g_trq = cic_clamp((int)(260.0 + 230.0 * (0.5 + 0.5 * sin(t * 0.55))), 80, 560);
    g_pwr = cic_clamp((g_trq * g_rpm) / 7024, 15, 315);
    g_cool = cic_clamp((int)(90.0 + 3.0 * sin(t * 0.12)), 70, 105);
    g_oil = cic_clamp((int)(98.0 + 6.0 * sin(t * 0.08 + 0.4)), 75, 118);
    g_batt_mv = cic_clamp((int)(14150.0 + 150.0 * sin(t * 0.3)), 13500, 14600);
    g_spd = cic_clamp((int)(92.0 + 68.0 * (0.5 + 0.5 * sin(t * 0.35))), 0, 220);
}

static void publish_rows(void)
{
    const char *rows[2];
    if (g_visible) return;
    rows[0] = "Ouvrir Mini View"; rows[1] = g_cfg.enabled ? "Bandeau: ACTIF" : "Bandeau: INACTIF";
    cfw_hmi_rows(rows, 2);
}

static void update_options(void)
{
    const char *names[5] = { "Theme CIC", "Eclairage", "Bandeau actif", "Source", "Effacer bandeau" };
    const char *vals[5];
    vals[0] = CIC_OEM_THEMES[g_theme_idx].name;
    vals[1] = g_night_mode ? "Nuit Ambre" : "Jour";
    vals[2] = g_cfg.enabled ? "ACTIF" : "INACTIF";
    vals[3] = g_sim_mode ? "Simulation" : "ECU 0x12";
    vals[4] = "CLEAR";
    cic_shell_update_options(&g_sh, g_options_open, g_opt_idx, names, vals, g_theme_idx, g_night_mode);
}

static void update_ui(void);
static void apply_theme(void)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[g_theme_idx];
    if (!g_opened) return;
    cic_shell_apply_theme(&g_sh, g_theme_idx, g_night_mode);
    cic_style_flat(w_preview_bar, 0x100E0Cu, 0x060504u, 1, th->arc_mid, 2);
    cic_style_flat(w_cross_h, th->split_line, th->split_line, 0, th->split_line, 0);
    cic_style_flat(w_cross_v, th->split_line, th->split_line, 0, th->split_line, 0);
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_options();
    update_ui();
}

static void apply_view(void)
{
    if (!g_opened) return;
    if (g_view == 0) {
        lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Mini View");
    } else {
        lv_obj_add_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Apercu Live");
    }
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_ui();
}

static void update_ui(void)
{
    char a[32], b[32], line[72], buf[40];
    int i, tc, ta, bd;
    unsigned main_txt = g_night_mode ? CIC_COL_AMBER_NIGHT : CIC_COL_TEXT_DAY;
    if (!g_opened || !g_visible) return;
    cic_shell_update_clock(&g_sh);
    if (g_sh.split_src) lv_label_set_text(g_sh.split_src, g_sim_mode ? "SIM" : "ECU");

    fmt_metric(g_cfg.slot1, a, sizeof a, 1); fmt_metric(g_cfg.slot2, b, sizeof b, 1);
    snprintf(line, sizeof line, g_cfg.enabled ? "%s   |   %s" : "Bandeau desactive", a, b);
    lv_label_set_text(w_preview_lbl, line);

    for (i = 0; i < 3; ++i) {
        int f = (g_view == 0 && !g_options_open && i == g_sel_row);
        cic_oem_style_row(w_cfg_row[i], f, g_theme_idx);
        lv_obj_set_style_text_color(w_cfg_k[i], cic_col(f ? 0xFFFFFFu : main_txt), 0);
    }
    lv_label_set_text(w_cfg_k[0], "Affichage dans les menus CIC");
    lv_label_set_text(w_cfg_v[0], g_cfg.enabled ? "ACTIF" : "INACTIF");
    lv_obj_set_style_text_color(w_cfg_v[0], cic_col(g_cfg.enabled ? CIC_TXT_OK : CIC_TXT_ALERT), 0);
    lv_label_set_text(w_cfg_k[1], "Valeur 1 (gauche)");
    lv_label_set_text(w_cfg_v[1], METRIC_NAMES[g_cfg.slot1]);
    lv_obj_set_style_text_color(w_cfg_v[1], cic_col(CIC_OEM_THEMES[g_theme_idx].title), 0);
    lv_label_set_text(w_cfg_k[2], "Valeur 2 (droite)");
    lv_label_set_text(w_cfg_v[2], METRIC_NAMES[g_cfg.slot2]);
    lv_obj_set_style_text_color(w_cfg_v[2], cic_col(CIC_OEM_THEMES[g_theme_idx].title), 0);

    if (!g_options_open && g_view == 0) {
        cic_shell_point_connector(&g_sh, g_sh.zone_x + 8, g_sh.zone_y + 148 + g_sel_row * 74 + 32, 1);
    }

    lv_label_set_text(w_card_k[0], METRIC_NAMES[g_cfg.slot1]); fmt_metric(g_cfg.slot1, buf, sizeof buf, 0); lv_label_set_text(w_card_v[0], buf);
    lv_label_set_text(w_card_k[1], METRIC_NAMES[g_cfg.slot2]); fmt_metric(g_cfg.slot2, buf, sizeof buf, 0); lv_label_set_text(w_card_v[1], buf);
    lv_label_set_text(w_card_k[2], "Pression Turbo");            fmt_metric(2, buf, sizeof buf, 0);           lv_label_set_text(w_card_v[2], buf);
    lv_label_set_text(w_card_k[3], "Regime Moteur");             fmt_metric(5, buf, sizeof buf, 0);           lv_label_set_text(w_card_v[3], buf);

    tc = g_turbo_mbar / 10; ta = tc < 0 ? -tc : tc; bd = g_batt_mv / 100;
    snprintf(buf, sizeof buf, "%d C", g_cool);
    cic_shell_set_split_row(&g_sh, 0, "Temp. Eau", buf, "", g_cool, 40, 120, 0, g_theme_idx, g_night_mode);
    snprintf(buf, sizeof buf, "%d C", g_oil);
    cic_shell_set_split_row(&g_sh, 1, "Temp. Huile", buf, "", g_oil, 40, 150, 0, g_theme_idx, g_night_mode);
    snprintf(buf, sizeof buf, "%s%d.%02d bar", tc < 0 ? "-" : "+", ta / 100, ta % 100);
    cic_shell_set_split_row(&g_sh, 2, "Pression Turbo", buf, "", tc, -50, 250, tc < 0 ? 1 : 0, g_theme_idx, g_night_mode);
    snprintf(buf, sizeof buf, "%d tr/m", g_rpm);
    cic_shell_set_split_row(&g_sh, 3, "Regime Moteur", buf, "", g_rpm, 0, 7000, g_rpm >= 5500 ? 2 : 0, g_theme_idx, g_night_mode);
    snprintf(buf, sizeof buf, "%d.%d V", bd / 10, bd % 10);
    cic_shell_set_split_row(&g_sh, 4, "Tension Batterie", buf, "", bd, 105, 155, 0, g_theme_idx, g_night_mode);

    if (g_options_open) update_options();
}

static int cb_start(void) { load_cfg(); step_sim(100u); cfw_log("cic-mini-view 1.0.0 started"); publish_rows(); push_notice(); return 0; }
static void cb_stop(void) { cfw_hmi_notice("", CICFW_NOTICE_FIXED, 0); cfw_log("cic-mini-view stopped"); }

static int cb_open(CicFwUi *ui, int width, int height)
{
    static const char *const tb[4] = { "CFG", "VUE", "ON", "OPT" };
    int i, w, cw;
    (void)ui;
    if (cic_shell_create(&g_sh, width, height, tb, "Mini View", "Valeurs live") != 0) return -1;
    w = g_sh.zone_w - 16;

    w_view0 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view0, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view0, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view0, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view0, 0, 0);
    lv_obj_set_style_pad_all(w_view0, 0, 0); lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_SCROLLABLE);

    cic_mk_label(w_view0, "Apercu du bandeau persistant (ligne Check Control BMW)", &lv_font_montserrat_14, CIC_COL_MUTED_DAY);
    lv_obj_set_pos(lv_obj_get_child(w_view0, 0), 12, 26);

    w_preview_bar = lv_obj_create(w_view0);
    lv_obj_set_pos(w_preview_bar, 8, 56); lv_obj_set_size(w_preview_bar, w, 62);
    w_preview_lbl = cic_mk_label(w_preview_bar, "", &lv_font_montserrat_28, CIC_COL_TEXT_DAY);
    lv_obj_center(w_preview_lbl);

    for (i = 0; i < 3; ++i) {
        w_cfg_row[i] = lv_obj_create(w_view0);
        lv_obj_set_pos(w_cfg_row[i], 8, 148 + i * 74); lv_obj_set_size(w_cfg_row[i], w, 64);
        w_cfg_k[i] = cic_mk_label(w_cfg_row[i], "", &lv_font_montserrat_20, CIC_COL_TEXT_DAY);
        lv_obj_align(w_cfg_k[i], LV_ALIGN_LEFT_MID, 16, 0);
        w_cfg_v[i] = cic_mk_label(w_cfg_row[i], "", &lv_font_montserrat_20, CIC_OEM_THEMES[g_theme_idx].title);
        lv_obj_align(w_cfg_v[i], LV_ALIGN_RIGHT_MID, -16, 0);
    }

    w_view1 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view1, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view1, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view1, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view1, 0, 0);
    lv_obj_set_style_pad_all(w_view1, 0, 0); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_SCROLLABLE);

    /* Open 2x2 hairline crosshair grid */
    cw = (g_sh.zone_w - 32) / 2;
    w_cross_h = lv_obj_create(w_view1);
    lv_obj_set_pos(w_cross_h, 16, g_sh.zone_h / 2); lv_obj_set_size(w_cross_h, g_sh.zone_w - 32, 1);
    w_cross_v = lv_obj_create(w_view1);
    lv_obj_set_pos(w_cross_v, 16 + cw, 28); lv_obj_set_size(w_cross_v, 1, g_sh.zone_h - 56);

    for (i = 0; i < 4; ++i) {
        int cx = 16 + (i % 2) * cw + cw / 2;
        int cy = (i / 2 == 0) ? 74 : (g_sh.zone_h / 2 + 54);
        w_card_k[i] = cic_mk_label(w_view1, "", &lv_font_montserrat_14, CIC_COL_MUTED_DAY);
        lv_obj_set_pos(w_card_k[i], cx - 90, cy); lv_obj_set_width(w_card_k[i], 180);
        lv_obj_set_style_text_align(w_card_k[i], LV_TEXT_ALIGN_CENTER, 0);
        w_card_v[i] = cic_mk_label(w_view1, "", &lv_font_montserrat_28, CIC_COL_TEXT_DAY);
        lv_obj_set_pos(w_card_v[i], cx - 110, cy + 42); lv_obj_set_width(w_card_v[i], 220);
        lv_obj_set_style_text_align(w_card_v[i], LV_TEXT_ALIGN_CENTER, 0);
    }

    cic_shell_finalize_zorder(&g_sh, 0);
    g_opened = 1; g_visible = 1;
    apply_theme(); apply_view();
    return 0;
}

static void cb_visible(int on) { g_visible = on != 0; if (g_visible) update_ui(); else { g_options_open = 0; publish_rows(); } }
static void toggle_enabled(void) { g_cfg.enabled = !g_cfg.enabled; save_cfg(); push_notice(); if (!g_visible) publish_rows(); if (g_visible) update_ui(); }

static void activate_option(void)
{
    if (g_opt_idx == 0) { g_theme_idx = (g_theme_idx + 1) % CIC_OEM_THEME_COUNT; apply_theme(); }
    else if (g_opt_idx == 1) { g_night_mode = !g_night_mode; apply_theme(); }
    else if (g_opt_idx == 2) { toggle_enabled(); update_options(); }
    else if (g_opt_idx == 3) { g_sim_mode = !g_sim_mode; update_options(); }
    else if (g_opt_idx == 4) { g_cfg.enabled = 0; save_cfg(); push_notice(); update_options(); update_ui(); }
}

static int cb_key(const CicFwKeyEventV1 *k)
{
    if (!k || !k->pressed) return 0;
    if (k->key == CICFW_KEY_BACK) {
        if (g_options_open) { g_options_open = 0; update_options(); update_ui(); return 1; }
        cfw_hmi_fullscreen(0); return 1;
    }
    if (k->key == CICFW_KEY_CW || k->key == CICFW_KEY_DOWN) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 1) % 5; update_options(); }
        else if (g_view == 0) { g_sel_row = (g_sel_row + 1) % 3; update_ui(); }
        else { g_tb_idx = (g_tb_idx + 1) % 4; cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 0, g_theme_idx, g_night_mode); }
        return 1;
    }
    if (k->key == CICFW_KEY_CCW || k->key == CICFW_KEY_UP) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 4) % 5; update_options(); }
        else if (g_view == 0) { g_sel_row = (g_sel_row + 2) % 3; update_ui(); }
        else { g_tb_idx = (g_tb_idx + 3) % 4; cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 0, g_theme_idx, g_night_mode); }
        return 1;
    }
    if (k->key == CICFW_KEY_RIGHT) {
        if (!g_options_open) { g_options_open = 1; update_options(); cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 1, g_theme_idx, g_night_mode); }
        return 1;
    }
    if (k->key == CICFW_KEY_LEFT) {
        if (g_options_open) { g_options_open = 0; update_options(); update_ui(); }
        else { g_view = !g_view; g_tb_idx = g_view; apply_view(); }
        return 1;
    }
    if (k->key == CICFW_KEY_PUSH) {
        if (g_options_open) activate_option();
        else if (g_view == 0) {
            if (g_sel_row == 0) toggle_enabled();
            else if (g_sel_row == 1) { g_cfg.slot1 = (g_cfg.slot1 + 1) % METRIC_COUNT; save_cfg(); push_notice(); update_ui(); }
            else { g_cfg.slot2 = (g_cfg.slot2 + 1) % METRIC_COUNT; save_cfg(); push_notice(); update_ui(); }
        } else { g_view = 0; g_tb_idx = 0; apply_view(); }
        return 1;
    }
    return 0;
}

static void cb_select(int row) { if (row == 0) cfw_hmi_fullscreen(1); else if (row == 1) toggle_enabled(); }
static void cb_tick(uint32_t elapsed_ms)
{
    if (g_sim_mode) step_sim(elapsed_ms);
    g_notice_accum += elapsed_ms;
    if (g_cfg.enabled && g_notice_accum >= 1000u) { g_notice_accum = 0; push_notice(); }
    g_ui_accum += elapsed_ms;
    if (g_visible && g_ui_accum >= 250u) { g_ui_accum = 0; update_ui(); }
}

static const CfwApp app = {
    .abi = CFW_APP_ABI, .struct_size = sizeof(CfwApp),
    .flags = CFW_APP_OWN_UI | CFW_APP_BACKGROUND, .contract = CICFW_UI_CONTRACT,
    .start = cb_start, .stop = cb_stop, .open = cb_open,
    .visible = cb_visible, .key = cb_key, .tick = cb_tick, .select = cb_select,
};
const CfwApp *cfw_app_query(void) { return &app; }
