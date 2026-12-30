/*
 * cic-perf-timer — Authentic BMW CIC Performance Timer (R04)
 * Open M-style hairline telemetry grid (no card borders), crisp lv_chart curve,
 * default Multimedia (Champagne) theme matching CD/Multimedia menu.
 */
#include "cic_oem_ui.h"
#include <math.h>

#define CHART_PTS 48
#define MAX_RUNS  4

typedef struct PerfBest {
    uint32_t magic;
    uint32_t t0_50_ms, t0_100_ms, t0_150_ms, t80_120_ms, t_qmile_ms, t_brk_ms;
    int vmax_kmh;
} PerfBest;

typedef struct RunEntry {
    int valid;
    uint32_t t0_100_ms, t80_120_ms, t_qmile_ms;
    int vmax_kmh;
} RunEntry;

static CicOemShell g_sh;
static int g_visible = 0, g_opened = 0;
static int g_view = 0, g_tb_idx = 0;
static int g_options_open = 0, g_opt_idx = 0;
static int g_theme_idx = CIC_DEFAULT_THEME, g_night_mode = 0;
static int g_discipline = 0, g_sim_mode = 1;

static uint32_t g_sim_ms = 0, g_run_ms = 0, g_sample_accum = 0, g_ui_accum = 0;
static int g_speed_kmh = 0, g_prev_speed = 0, g_phase = 0, g_run_vmax = 0;
static double g_dist_m = 0.0;
static uint32_t g_t0_50 = 0, g_t0_100 = 0, g_t0_150 = 0, g_t80_120 = 0, g_t_qmile = 0, g_t_brk = 0;
static uint32_t g_t80_start = 0, g_tbrk_start = 0;
static PerfBest g_best;
static RunEntry g_runs[MAX_RUNS];

static lv_obj_t *w_view0, *w_view1;
static lv_obj_t *w_speed_lbl, *w_speed_unit, *w_state_box, *w_state_lbl, *w_bar_spd;
static lv_obj_t *w_grid_h[2], *w_grid_v[2];
static lv_obj_t *w_card_k[6], *w_card_v[6];
static lv_obj_t *w_chart;
static lv_chart_series_t *w_ser;
static lv_obj_t *w_run_row[MAX_RUNS], *w_run_lbl[MAX_RUNS];

static void save_best(void) { g_best.magic = 0x43504631u; cfw_file_write(CFW_DATA, "perf_best.bin", &g_best, (uint32_t)sizeof(g_best)); }
static void load_best(void)
{
    PerfBest tmp;
    long n = cfw_file_read(CFW_DATA, "perf_best.bin", 0, &tmp, (uint32_t)sizeof(tmp));
    if (n == (long)sizeof(tmp) && tmp.magic == 0x43504631u) g_best = tmp;
    else memset(&g_best, 0, sizeof g_best);
}

static void reset_run(void)
{
    g_phase = 0; g_run_ms = 0; g_dist_m = 0.0;
    g_t0_50 = g_t0_100 = g_t0_150 = g_t80_120 = g_t_qmile = g_t_brk = 0;
    g_t80_start = g_tbrk_start = 0; g_run_vmax = 0;
    if (w_chart && w_ser) { lv_chart_set_all_value(w_chart, w_ser, 0); lv_chart_refresh(w_chart); }
}

static void fmt_sec(char *out, size_t cap, uint32_t ms)
{
    if (ms == 0) snprintf(out, cap, "--.-- s");
    else snprintf(out, cap, "%u.%02u s", (unsigned)(ms / 1000u), (unsigned)((ms % 1000u) / 10u));
}

static void update_best(void)
{
    int chg = 0;
    if (g_t0_50 && (!g_best.t0_50_ms || g_t0_50 < g_best.t0_50_ms)) { g_best.t0_50_ms = g_t0_50; chg = 1; }
    if (g_t0_100 && (!g_best.t0_100_ms || g_t0_100 < g_best.t0_100_ms)) { g_best.t0_100_ms = g_t0_100; chg = 1; }
    if (g_t0_150 && (!g_best.t0_150_ms || g_t0_150 < g_best.t0_150_ms)) { g_best.t0_150_ms = g_t0_150; chg = 1; }
    if (g_t80_120 && (!g_best.t80_120_ms || g_t80_120 < g_best.t80_120_ms)) { g_best.t80_120_ms = g_t80_120; chg = 1; }
    if (g_t_qmile && (!g_best.t_qmile_ms || g_t_qmile < g_best.t_qmile_ms)) { g_best.t_qmile_ms = g_t_qmile; chg = 1; }
    if (g_t_brk && (!g_best.t_brk_ms || g_t_brk < g_best.t_brk_ms)) { g_best.t_brk_ms = g_t_brk; chg = 1; }
    if (g_run_vmax > g_best.vmax_kmh) { g_best.vmax_kmh = g_run_vmax; chg = 1; }
    if (chg) save_best();
}

static void push_run_history(void)
{
    int i;
    for (i = MAX_RUNS - 1; i > 0; --i) g_runs[i] = g_runs[i - 1];
    g_runs[0] = (RunEntry){ 1, g_t0_100, g_t80_120, g_t_qmile, g_run_vmax };
}

static void step_sim(uint32_t dt_ms)
{
    double cyc, spd = 0.0;
    g_sim_ms += dt_ms;
    cyc = fmod((double)g_sim_ms * 0.001, 20.0);
    if (cyc < 1.2) spd = 0.0;
    else if (cyc < 14.2) { double p = (cyc - 1.2) / 13.0; spd = 212.0 * (1.0 - exp(-2.7 * p)) / (1.0 - exp(-2.7)); }
    else if (cyc < 18.2) { double p = (cyc - 14.2) / 4.0; spd = 212.0 * (1.0 - p); }
    else spd = 0.0;

    g_prev_speed = g_speed_kmh;
    g_speed_kmh = cic_clamp((int)(spd + 0.5), 0, 280);
    if (g_phase == 0 && g_speed_kmh >= 3 && g_prev_speed < 3) {
        g_phase = 1; g_run_ms = 0; g_dist_m = 0.0;
        g_t0_50 = g_t0_100 = g_t0_150 = g_t80_120 = g_t_qmile = g_t_brk = 0;
        g_t80_start = g_tbrk_start = 0; g_run_vmax = 0;
    }
    if (g_phase == 1) {
        g_run_ms += dt_ms;
        g_dist_m += ((double)g_speed_kmh / 3.6) * ((double)dt_ms * 0.001);
        if (g_speed_kmh > g_run_vmax) g_run_vmax = g_speed_kmh;
        if (!g_t0_50 && g_speed_kmh >= 50) g_t0_50 = g_run_ms;
        if (!g_t0_100 && g_speed_kmh >= 100) g_t0_100 = g_run_ms;
        if (!g_t0_150 && g_speed_kmh >= 150) g_t0_150 = g_run_ms;
        if (!g_t80_start && g_speed_kmh >= 80) g_t80_start = g_run_ms;
        if (g_t80_start && !g_t80_120 && g_speed_kmh >= 120) g_t80_120 = g_run_ms - g_t80_start;
        if (!g_t_qmile && g_dist_m >= 402.3) g_t_qmile = g_run_ms;
        if (g_run_vmax >= 110 && g_prev_speed > 100 && g_speed_kmh <= 100 && !g_tbrk_start) g_tbrk_start = g_run_ms;
        if (g_tbrk_start && !g_t_brk && g_speed_kmh <= 5) {
            g_t_brk = g_run_ms - g_tbrk_start; g_phase = 2; update_best(); push_run_history();
        }
        g_sample_accum += dt_ms;
        if (w_chart && w_ser && g_sample_accum >= 350u) {
            g_sample_accum = 0;
            if (g_run_ms > 500u && g_run_ms < 900u) lv_chart_set_all_value(w_chart, w_ser, 0);
            if (g_run_ms > 7000u) lv_chart_set_next_value(w_chart, w_ser, g_speed_kmh);
        }
    }
}

static void publish_rows(void)
{
    const char *rows[2];
    if (g_visible) return;
    rows[0] = "Ouvrir Perf Timer"; rows[1] = "Reinitialiser records";
    cfw_hmi_rows(rows, 2);
}

static void update_options(void)
{
    static const char *const disc[3] = { "0-100 km/h", "80-120 km/h", "Freinage 100-0" };
    const char *names[5] = { "Theme CIC", "Eclairage", "Discipline", "Source", "Effacer records" };
    const char *vals[5];
    vals[0] = CIC_OEM_THEMES[g_theme_idx].name;
    vals[1] = g_night_mode ? "Nuit Ambre" : "Jour";
    vals[2] = disc[g_discipline];
    vals[3] = g_sim_mode ? "Simulation" : "ECU Vitesse";
    vals[4] = "RESET";
    cic_shell_update_options(&g_sh, g_options_open, g_opt_idx, names, vals, g_theme_idx, g_night_mode);
}

static void update_ui(void);
static void apply_theme(void)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[g_theme_idx];
    int i;
    if (!g_opened) return;
    cic_shell_apply_theme(&g_sh, g_theme_idx, g_night_mode);
    lv_obj_set_style_text_color(w_speed_unit, cic_col(g_night_mode ? CIC_COL_AMBER_DIM : th->title), 0);
    for (i = 0; i < 2; ++i) {
        cic_style_flat(w_grid_h[i], th->split_line, th->split_line, 0, th->split_line, 0);
        cic_style_flat(w_grid_v[i], th->split_line, th->split_line, 0, th->split_line, 0);
    }
    for (i = 0; i < MAX_RUNS; ++i) cic_oem_style_row(w_run_row[i], 0, g_theme_idx);
    if (w_chart && w_ser) {
        lv_obj_set_style_border_color(w_chart, cic_col(th->split_line), 0);
        lv_chart_set_series_color(w_chart, w_ser, cic_col(th->needle));
    }
    cic_set_bar_tone(w_bar_spd, 0, g_theme_idx);
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_options();
    update_ui();
}

static void apply_view(void)
{
    if (!g_opened) return;
    if (g_view == 0) {
        lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Perf Timer");
    } else {
        lv_obj_add_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Courbe & Runs");
    }
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_ui();
}

static void update_ui(void)
{
    char buf[64], b2[32];
    int i;
    unsigned main_txt = g_night_mode ? CIC_COL_AMBER_NIGHT : CIC_COL_TEXT_DAY;
    if (!g_opened || !g_visible) return;
    cic_shell_update_clock(&g_sh);
    if (g_sh.split_src) lv_label_set_text(g_sh.split_src, g_sim_mode ? "SIM" : "ECU");

    snprintf(buf, sizeof buf, "%d", g_speed_kmh);
    lv_label_set_text(w_speed_lbl, buf);
    lv_obj_set_style_text_color(w_speed_lbl, cic_col(g_speed_kmh >= 180 ? CIC_TXT_ALERT : main_txt), 0);
    lv_bar_set_value(w_bar_spd, cic_clamp(g_speed_kmh, 0, 260), LV_ANIM_OFF);
    cic_set_bar_tone(w_bar_spd, g_speed_kmh >= 180 ? 2 : 0, g_theme_idx);

    if (g_phase == 0) { lv_label_set_text(w_state_lbl, "PRET"); cic_style_flat(w_state_box, 0x161B17u, 0x0C0F0Cu, 1, CIC_COL_GREEN, 2); }
    else if (g_phase == 1) { lv_label_set_text(w_state_lbl, "RUN EN COURS"); cic_style_flat(w_state_box, 0x221610u, 0x0A0807u, 1, CIC_COL_ORANGE, 2); }
    else { lv_label_set_text(w_state_lbl, "TERMINE"); cic_style_flat(w_state_box, 0x1A1E22u, 0x0B0D10u, 1, CIC_COL_BLUE, 2); }

    fmt_sec(buf, sizeof buf, g_t0_50);   lv_label_set_text(w_card_v[0], buf);
    fmt_sec(buf, sizeof buf, g_t0_100);  lv_label_set_text(w_card_v[1], buf);
    fmt_sec(buf, sizeof buf, g_t0_150);  lv_label_set_text(w_card_v[2], buf);
    fmt_sec(buf, sizeof buf, g_t80_120); lv_label_set_text(w_card_v[3], buf);
    fmt_sec(buf, sizeof buf, g_t_qmile); lv_label_set_text(w_card_v[4], buf);
    fmt_sec(buf, sizeof buf, g_t_brk);   lv_label_set_text(w_card_v[5], buf);

    for (i = 0; i < MAX_RUNS; ++i) {
        if (g_runs[i].valid) {
            fmt_sec(b2, sizeof b2, g_runs[i].t0_100_ms);
            snprintf(buf, sizeof buf, "#%d   0-100: %s   Vmax: %d km/h", i + 1, b2, g_runs[i].vmax_kmh);
            lv_label_set_text(w_run_lbl[i], buf);
            lv_obj_set_style_text_color(w_run_lbl[i], cic_col(main_txt), 0);
        } else {
            snprintf(buf, sizeof buf, "#%d   Aucun run enregistre", i + 1);
            lv_label_set_text(w_run_lbl[i], buf);
            lv_obj_set_style_text_color(w_run_lbl[i], cic_col(CIC_COL_DIM_DAY), 0);
        }
    }

    fmt_sec(buf, sizeof buf, g_best.t0_50_ms);
    cic_shell_set_split_row(&g_sh, 0, "Best 0-50 km/h", buf, "", g_best.t0_50_ms ? 100 : 0, 0, 100, 0, g_theme_idx, g_night_mode);
    fmt_sec(buf, sizeof buf, g_best.t0_100_ms);
    cic_shell_set_split_row(&g_sh, 1, "Best 0-100 km/h", buf, "", g_best.t0_100_ms ? 100 : 0, 0, 100, 0, g_theme_idx, g_night_mode);
    fmt_sec(buf, sizeof buf, g_best.t80_120_ms);
    cic_shell_set_split_row(&g_sh, 2, "Best 80-120 km/h", buf, "", g_best.t80_120_ms ? 100 : 0, 0, 100, 0, g_theme_idx, g_night_mode);
    fmt_sec(buf, sizeof buf, g_best.t_qmile_ms);
    cic_shell_set_split_row(&g_sh, 3, "Best 1/4 mile", buf, "402 m", g_best.t_qmile_ms ? 100 : 0, 0, 100, 0, g_theme_idx, g_night_mode);
    snprintf(buf, sizeof buf, "%d km/h", g_best.vmax_kmh);
    cic_shell_set_split_row(&g_sh, 4, "Vmax enregistree", buf, "", g_best.vmax_kmh, 0, 260, g_best.vmax_kmh >= 200 ? 2 : 0, g_theme_idx, g_night_mode);

    if (g_options_open) update_options();
}

static int cb_start(void)
{
    int i;
    load_best();
    if (!g_best.t0_100_ms) {
        g_best.t0_50_ms = 1980; g_best.t0_100_ms = 4850; g_best.t0_150_ms = 9420;
        g_best.t80_120_ms = 2940; g_best.t_qmile_ms = 13120; g_best.t_brk_ms = 2840; g_best.vmax_kmh = 212;
        g_runs[0] = (RunEntry){ 1, 4850, 2940, 13120, 212 };
        g_runs[1] = (RunEntry){ 1, 4960, 3020, 13280, 208 };
    }
    for (i = 0; i < 65; ++i) step_sim(100u);
    cfw_log("cic-perf-timer 1.0.0 started");
    publish_rows();
    return 0;
}

static void cb_stop(void) { cfw_log("cic-perf-timer stopped"); }

static int cb_open(CicFwUi *ui, int width, int height)
{
    static const char *const tb[4] = { "RUN", "CRB", "RST", "OPT" };
    static const char *const titles[6] = { "0 - 50 km/h", "0 - 100 km/h", "0 - 150 km/h", "80 - 120 km/h", "1/4 mile (402m)", "100 - 0 Frein." };
    int i, cw;
    (void)ui;
    if (cic_shell_create(&g_sh, width, height, tb, "Perf Timer", "Records") != 0) return -1;

    w_view0 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view0, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view0, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view0, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view0, 0, 0);
    lv_obj_set_style_pad_all(w_view0, 0, 0); lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_SCROLLABLE);

    w_speed_lbl = cic_mk_label(w_view0, "0", &lv_font_montserrat_48, CIC_COL_TEXT_DAY);
    lv_obj_set_pos(w_speed_lbl, 20, 20);
    w_speed_unit = cic_mk_label(w_view0, "km/h", &lv_font_montserrat_20, CIC_OEM_THEMES[g_theme_idx].title);
    lv_obj_set_pos(w_speed_unit, 150, 42);

    w_state_box = lv_obj_create(w_view0);
    lv_obj_set_size(w_state_box, 174, 34);
    lv_obj_set_pos(w_state_box, g_sh.zone_w - 190, 28);
    w_state_lbl = cic_mk_label(w_state_box, "PRET", &lv_font_montserrat_14, 0xFFFFFFu);
    lv_obj_center(w_state_lbl);

    w_bar_spd = lv_bar_create(w_view0);
    lv_obj_set_pos(w_bar_spd, 16, 90);
    lv_obj_set_size(w_bar_spd, g_sh.zone_w - 32, 12);
    lv_bar_set_range(w_bar_spd, 0, 260);
    lv_obj_set_style_bg_color(w_bar_spd, cic_col(0x060605u), 0);
    lv_obj_set_style_border_width(w_bar_spd, 1, 0);
    lv_obj_set_style_border_color(w_bar_spd, cic_col(0x3B3934u), 0);
    lv_obj_set_style_radius(w_bar_spd, 0, 0);

    /* Open BMW M-style hairline grid (2 horizontal + 2 vertical 1px dividers, NO card borders) */
    cw = (g_sh.zone_w - 32) / 3;
    for (i = 0; i < 2; ++i) {
        w_grid_h[i] = lv_obj_create(w_view0);
        lv_obj_set_pos(w_grid_h[i], 16, 126 + i * 140);
        lv_obj_set_size(w_grid_h[i], g_sh.zone_w - 32, 1);

        w_grid_v[i] = lv_obj_create(w_view0);
        lv_obj_set_pos(w_grid_v[i], 16 + (i + 1) * cw, 134);
        lv_obj_set_size(w_grid_v[i], 1, 266);
    }

    for (i = 0; i < 6; ++i) {
        int col = i % 3, row = i / 3;
        int cx = 16 + col * cw + cw / 2;
        int cy = 148 + row * 140;
        w_card_k[i] = cic_mk_label(w_view0, titles[i], &lv_font_montserrat_14, CIC_COL_MUTED_DAY);
        lv_obj_set_pos(w_card_k[i], cx - 72, cy + 4);
        lv_obj_set_width(w_card_k[i], 144);
        lv_obj_set_style_text_align(w_card_k[i], LV_TEXT_ALIGN_CENTER, 0);

        w_card_v[i] = cic_mk_label(w_view0, "--.-- s", &lv_font_montserrat_28, CIC_COL_TEXT_DAY);
        lv_obj_set_pos(w_card_v[i], cx - 80, cy + 44);
        lv_obj_set_width(w_card_v[i], 160);
        lv_obj_set_style_text_align(w_card_v[i], LV_TEXT_ALIGN_CENTER, 0);
    }

    w_view1 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view1, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view1, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view1, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view1, 0, 0);
    lv_obj_set_style_pad_all(w_view1, 0, 0); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_SCROLLABLE);

    w_chart = lv_chart_create(w_view1);
    lv_obj_set_pos(w_chart, 16, 16);
    lv_obj_set_size(w_chart, g_sh.zone_w - 32, 196);
    lv_chart_set_type(w_chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(w_chart, CHART_PTS);
    lv_chart_set_range(w_chart, LV_CHART_AXIS_PRIMARY_Y, 0, 240);
    lv_chart_set_div_line_count(w_chart, 4, 6);
    cic_style_flat(w_chart, 0x100F0Du, 0x070706u, 1, 0x3B3934u, 0);
    w_ser = lv_chart_add_series(w_chart, cic_col(CIC_COL_ORANGE), LV_CHART_AXIS_PRIMARY_Y);
    lv_obj_set_style_line_color(w_chart, cic_col(0x2B2822u), LV_PART_MAIN);
    lv_obj_set_style_line_width(w_chart, 1, LV_PART_MAIN);
    lv_obj_set_style_line_opa(w_chart, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_line_width(w_chart, 3, LV_PART_ITEMS);
    lv_obj_set_style_line_opa(w_chart, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_size(w_chart, 0, LV_PART_INDICATOR);
    {
        static const int sample_curve[CHART_PTS] = {
            0, 0, 12, 28, 44, 59, 73, 86, 98, 109, 119, 128, 136, 144, 151, 158,
            164, 170, 175, 180, 184, 188, 192, 195, 198, 201, 204, 206, 208, 210,
            212, 212, 198, 182, 165, 148, 130, 112, 94, 76, 58, 41, 25, 12, 4, 0, 0, 0
        };
        int k;
        for (k = 0; k < CHART_PTS; ++k) lv_chart_set_next_value(w_chart, w_ser, sample_curve[k]);
        lv_chart_refresh(w_chart);
    }

    for (i = 0; i < MAX_RUNS; ++i) {
        w_run_row[i] = lv_obj_create(w_view1);
        lv_obj_set_pos(w_run_row[i], 16, 224 + i * 48);
        lv_obj_set_size(w_run_row[i], g_sh.zone_w - 32, 44);
        w_run_lbl[i] = cic_mk_label(w_run_row[i], "", &lv_font_montserrat_14, CIC_COL_TEXT_DAY);
        lv_obj_align(w_run_lbl[i], LV_ALIGN_LEFT_MID, 12, 0);
    }

    cic_shell_finalize_zorder(&g_sh, 0);
    g_opened = 1; g_visible = 1;
    apply_theme(); apply_view();
    return 0;
}

static void cb_visible(int on) { g_visible = on != 0; if (g_visible) update_ui(); else { g_options_open = 0; publish_rows(); } }

static void activate_option(void)
{
    if (g_opt_idx == 0) { g_theme_idx = (g_theme_idx + 1) % CIC_OEM_THEME_COUNT; apply_theme(); }
    else if (g_opt_idx == 1) { g_night_mode = !g_night_mode; apply_theme(); }
    else if (g_opt_idx == 2) { g_discipline = (g_discipline + 1) % 3; update_options(); }
    else if (g_opt_idx == 3) { g_sim_mode = !g_sim_mode; update_options(); }
    else if (g_opt_idx == 4) { memset(&g_best, 0, sizeof g_best); save_best(); reset_run(); update_ui(); }
}

static int cb_key(const CicFwKeyEventV1 *k)
{
    if (!k || !k->pressed) return 0;
    if (k->key == CICFW_KEY_BACK) {
        if (g_options_open) { g_options_open = 0; update_options(); cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 0, g_theme_idx, g_night_mode); return 1; }
        cfw_hmi_fullscreen(0); return 1;
    }
    if (k->key == CICFW_KEY_CW || k->key == CICFW_KEY_DOWN) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 1) % 5; update_options(); }
        else { g_tb_idx = (g_tb_idx + 1) % 4; if (g_tb_idx <= 1) { g_view = g_tb_idx; apply_view(); } else cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 0, g_theme_idx, g_night_mode); }
        return 1;
    }
    if (k->key == CICFW_KEY_CCW || k->key == CICFW_KEY_UP) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 4) % 5; update_options(); }
        else { g_tb_idx = (g_tb_idx + 3) % 4; if (g_tb_idx <= 1) { g_view = g_tb_idx; apply_view(); } else cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 0, g_theme_idx, g_night_mode); }
        return 1;
    }
    if (k->key == CICFW_KEY_RIGHT) {
        if (!g_options_open) { g_options_open = 1; update_options(); cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 1, g_theme_idx, g_night_mode); }
        return 1;
    }
    if (k->key == CICFW_KEY_LEFT) {
        if (g_options_open) { g_options_open = 0; update_options(); cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 0, g_theme_idx, g_night_mode); }
        else { g_view = !g_view; g_tb_idx = g_view; apply_view(); }
        return 1;
    }
    if (k->key == CICFW_KEY_PUSH) {
        if (g_options_open) activate_option();
        else if (g_tb_idx == 2) { reset_run(); update_ui(); }
        else if (g_tb_idx == 3) { g_options_open = 1; update_options(); cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 1, g_theme_idx, g_night_mode); }
        else { g_view = !g_view; g_tb_idx = g_view; apply_view(); }
        return 1;
    }
    return 0;
}

static void cb_select(int row)
{
    if (row == 0) cfw_hmi_fullscreen(1);
    else if (row == 1) { memset(&g_best, 0, sizeof g_best); save_best(); reset_run(); cfw_hmi_notice("Records effaces", 2500, 0); }
}

static void cb_tick(uint32_t elapsed_ms)
{
    if (g_sim_mode) step_sim(elapsed_ms);
    g_ui_accum += elapsed_ms;
    if (g_visible && g_ui_accum >= 150u) { g_ui_accum = 0; update_ui(); }
}

static const CfwApp app = {
    .abi = CFW_APP_ABI, .struct_size = sizeof(CfwApp),
    .flags = CFW_APP_OWN_UI | CFW_APP_BACKGROUND, .contract = CICFW_UI_CONTRACT,
    .start = cb_start, .stop = cb_stop, .open = cb_open,
    .visible = cb_visible, .key = cb_key, .tick = cb_tick, .select = cb_select,
};
const CfwApp *cfw_app_query(void) { return &app; }
