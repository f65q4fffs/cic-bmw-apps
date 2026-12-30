/*
 * cic-sport-gauges — BMW CIC OEM Sport Displays & Turbo/Thermal (R01)
 * Uses shared cic_oem_ui.h: default Multimedia (Champagne) matching CD/Multimedia menu,
 * concentric rings, 3-layer metallic arcs, 88px glossy medallion, #E84210 connector,
 * 8 themes + Day/Night Amber in Options.
 */
#include "cic_oem_ui.h"
#include <math.h>

typedef struct Telemetry {
    int valid;
    int power_ch;     /* 0 .. 320 ch */
    int torque_nm;    /* 0 .. 600 Nm */
    int turbo_mbar;   /* -500 .. +2500 mbar */
    int oil_c;        /* 40 .. 160 C */
    int coolant_c;    /* 40 .. 120 C */
    int rpm;          /* 0 .. 7000 tr/min */
    int batt_mv;      /* 10500 .. 15500 mV */
    int iat_c;        /* 0 .. 90 C */
    int max_power_ch, max_torque_nm, max_turbo_mbar, max_oil_c;
    int max_coolant_c, max_rpm, max_batt_mv, max_iat_c;
    int ecu_mode, ecu_online, ecu_rc;
} Telemetry;

static CicOemShell g_sh;
static Telemetry g_tel;
static uint32_t g_sim_ms = 0;
static uint32_t g_ui_accum_ms = 0;
static uint32_t g_ecu_accum_ms = 0;
static int g_ecu_busy = 0;
static int g_ecu_last_log_rc = 9999;
static int g_ecu_last_log_online = -1;
static int g_visible = 0;
static int g_opened = 0;

static int g_view = 0;
static int g_tb_idx = 0;
static int g_options_open = 0;
static int g_opt_idx = 0;
static int g_theme_idx = CIC_DEFAULT_THEME;
static int g_night_mode = 0;
static int g_unit_kw = 0;

static int g_last_valid = -1, g_last_view = -1, g_last_mode = -1, g_last_online = -1, g_last_kw = -1;
static int g_last_power = -99999, g_last_torque = -99999, g_last_turbo = -99999;
static int g_last_oil = -99999, g_last_cool = -99999, g_last_rpm = -99999;
static int g_last_batt = -99999, g_last_iat = -99999;

typedef struct DialObj {
    lv_obj_t *slot, *meter, *top_lbl, *val_lbl, *unit_lbl, *peak_lbl;
    lv_meter_scale_t *scale;
    lv_meter_indicator_t *z1, *z2, *z3, *needle;
    int mn, mx;
} DialObj;

static lv_obj_t *w_view0, *w_view1;
static DialObj g_d_power, g_d_torque, g_d_boost, g_d_oil;

static int fmt_power_val(int ch) { return g_unit_kw ? (int)((double)ch * 0.7355 + 0.5) : ch; }
static const char *power_unit_str(void) { return g_unit_kw ? "kW" : "ch"; }
static void invalidate_cache(void) { g_last_valid = -1; }

static void reset_peaks(void)
{
    cfw_lock();
    g_tel.max_power_ch = 0;
    g_tel.max_torque_nm = 0;
    g_tel.max_turbo_mbar = -500;
    g_tel.max_oil_c = 0;
    g_tel.max_coolant_c = 0;
    g_tel.max_rpm = 0;
    g_tel.max_batt_mv = 0;
    g_tel.max_iat_c = 0;
    cfw_unlock();
    invalidate_cache();
}

static void update_peaks_locked(void)
{
    if (!g_tel.valid) return;
    if (g_tel.power_ch > g_tel.max_power_ch)     g_tel.max_power_ch = g_tel.power_ch;
    if (g_tel.torque_nm > g_tel.max_torque_nm)   g_tel.max_torque_nm = g_tel.torque_nm;
    if (g_tel.turbo_mbar > g_tel.max_turbo_mbar) g_tel.max_turbo_mbar = g_tel.turbo_mbar;
    if (g_tel.oil_c > g_tel.max_oil_c)           g_tel.max_oil_c = g_tel.oil_c;
    if (g_tel.coolant_c > g_tel.max_coolant_c)   g_tel.max_coolant_c = g_tel.coolant_c;
    if (g_tel.rpm > g_tel.max_rpm)               g_tel.max_rpm = g_tel.rpm;
    if (g_tel.batt_mv > g_tel.max_batt_mv)       g_tel.max_batt_mv = g_tel.batt_mv;
    if (g_tel.iat_c > g_tel.max_iat_c)           g_tel.max_iat_c = g_tel.iat_c;
}

static void step_simulation(uint32_t dt_ms)
{
    double t, cyc, ph, rpm, boost, load, torque, power, cool, oil, iat, batt;
    g_sim_ms += dt_ms;
    t = (double)g_sim_ms * 0.001;
    cyc = fmod(t, 22.0);
    if (cyc < 2.8) {
        rpm = 820.0 + 160.0 * sin(cyc * 2.2);
        boost = -0.22 + 0.05 * sin(cyc * 2.2);
        load = 0.08 + 0.03 * sin(cyc * 2.2);
    } else if (cyc < 7.0) {
        ph = (cyc - 2.8) / 4.2;
        rpm = 1300.0 + 4400.0 * (ph * ph * (3.0 - 2.0 * ph));
        boost = -0.08 + 1.62 * sin(ph * 3.14159 * 0.86);
        load = 0.28 + 0.68 * sin(ph * 3.14159 * 0.88);
    } else if (cyc < 7.5) {
        ph = (cyc - 7.0) / 0.5;
        rpm = 5700.0 - 2100.0 * ph;
        boost = 1.15 - 1.25 * ph;
        load = 0.72 - 0.55 * ph;
    } else if (cyc < 13.0) {
        ph = (cyc - 7.5) / 5.5;
        rpm = 3600.0 + 2350.0 * ph;
        boost = 0.30 + 1.56 * sin(ph * 3.14159 * 0.90);
        load = 0.48 + 0.50 * sin(ph * 3.14159 * 0.86);
    } else if (cyc < 17.5) {
        ph = (cyc - 13.0) / 4.5;
        rpm = 5400.0 - 2600.0 * ph;
        boost = 0.85 * (1.0 - ph) - 0.20 * ph;
        load = 0.45 * (1.0 - ph) + 0.12 * ph;
    } else {
        ph = (cyc - 17.5) / 4.5;
        rpm = 2800.0 - 1950.0 * ph + 90.0 * sin(t * 1.4);
        boost = 0.10 * (1.0 - ph) - 0.22 * ph;
        load = 0.18 * (1.0 - ph) + 0.08 * ph;
    }
    {
        double rn = (rpm - 1200.0) / 4500.0;
        if (rn < 0.0) rn = 0.0;
        if (rn > 1.0) rn = 1.0;
        torque = 65.0 + 485.0 * load * (0.72 + 0.28 * sin(rn * 3.14159));
        if (torque > 585.0) torque = 585.0;
        power = (torque * rpm) / 7023.5;
        if (power < 10.0) power = 10.0;
        if (power > 315.0) power = 315.0;
    }
    cool = 89.5 + 4.2 * sin(t * 0.14) + (load > 0.75 ? 1.5 : 0.0);
    oil  = 97.5 + 8.5 * sin(t * 0.09 + 0.5) + (boost > 1.2 ? 2.5 : 0.0);
    iat  = 30.5 + 8.5 * (0.5 + 0.5 * sin(t * 0.18 - 0.6)) + (boost > 1.2 ? 4.0 : 0.0);
    batt = 14.2 + 0.12 * sin(t * 0.35) - (rpm < 950.0 ? 0.08 : 0.0);

    cfw_lock();
    if (!g_tel.ecu_mode) {
        g_tel.valid = 1;
        g_tel.rpm = cic_clamp((int)rpm, 0, 7000);
        g_tel.turbo_mbar = cic_clamp((int)(boost * 1000.0), -500, 2500);
        g_tel.torque_nm = cic_clamp((int)torque, 0, 600);
        g_tel.power_ch = cic_clamp((int)power, 0, 320);
        g_tel.coolant_c = cic_clamp((int)cool, 40, 120);
        g_tel.oil_c = cic_clamp((int)oil, 40, 150);
        g_tel.iat_c = cic_clamp((int)iat, 0, 90);
        g_tel.batt_mv = cic_clamp((int)(batt * 1000.0), 10500, 15500);
        update_peaks_locked();
    }
    cfw_unlock();
}

static int g_job_rc, g_job_ok;
static int g_job_cool, g_job_oil, g_job_turbo, g_job_rpm, g_job_batt, g_job_iat;

static int query_word(unsigned did, int *out_val)
{
    uint8_t req[4];
    CfwCarStep step;
    CfwCarReply rep;
    int rc;
    req[0] = 0x2c; req[1] = 0x10;
    req[2] = (uint8_t)((did >> 8) & 0xffu);
    req[3] = (uint8_t)(did & 0xffu);
    step.bytes = req; step.size = 4;
    rc = cfw_car_query(0x12, &step, 1, 200, 600, &rep);
    if (rc == 0 && rep.size >= 4) {
        *out_val = (int)((rep.bytes[2] << 8) | rep.bytes[3]);
        return 0;
    }
    return rc == 0 ? -1 : rc;
}

static void ecu_job_work(void *unused)
{
    int v = 0, rc;
    (void)unused;
    g_job_ok = 0;
    rc = query_word(0x0001u, &v);
    g_job_rc = rc;
    if (rc != 0) return;
    g_job_cool = cic_clamp((v - 480) / 10, 40, 120);
    g_job_oil = g_job_cool + 6; g_job_turbo = 0; g_job_rpm = 800; g_job_batt = 14000; g_job_iat = 30;
    if (query_word(0x0005u, &v) == 0) g_job_rpm = cic_clamp(v, 0, 7000);
    if (query_word(0x000Au, &v) == 0) g_job_turbo = cic_clamp(v - 1000, -500, 2500);
    if (query_word(0x000Du, &v) == 0) g_job_batt = cic_clamp(v * 10, 10500, 15500);
    if (query_word(0x0010u, &v) == 0) g_job_oil = cic_clamp((v - 480) / 10, 40, 150);
    if (query_word(0x0011u, &v) == 0) g_job_iat = cic_clamp((v - 480) / 10, 0, 90);
    g_job_ok = 1;
}

static void ecu_job_done(void *unused)
{
    (void)unused;
    g_ecu_busy = 0;
    cfw_lock();
    g_tel.ecu_rc = g_job_rc;
    if (g_tel.ecu_mode) {
        if (g_job_ok) {
            g_tel.ecu_online = 1; g_tel.valid = 1;
            g_tel.coolant_c = g_job_cool; g_tel.oil_c = g_job_oil; g_tel.turbo_mbar = g_job_turbo;
            g_tel.rpm = g_job_rpm; g_tel.batt_mv = g_job_batt; g_tel.iat_c = g_job_iat;
            g_tel.torque_nm = cic_clamp((g_job_turbo + 300) / 4, 0, 600);
            g_tel.power_ch = cic_clamp((g_tel.torque_nm * g_tel.rpm) / 7024, 0, 320);
            update_peaks_locked();
        } else {
            g_tel.ecu_online = 0; g_tel.valid = 0;
        }
    }
    cfw_unlock();
    if (g_tel.ecu_mode && (g_tel.ecu_rc != g_ecu_last_log_rc || g_tel.ecu_online != g_ecu_last_log_online)) {
        g_ecu_last_log_rc = g_tel.ecu_rc;
        g_ecu_last_log_online = g_tel.ecu_online;
        cfw_log("ecu 0x12 rc=%d online=%d", g_tel.ecu_rc, g_tel.ecu_online);
    }
    invalidate_cache();
}

static void maybe_poll_ecu(uint32_t dt_ms)
{
    if (!g_tel.ecu_mode) return;
    g_ecu_accum_ms += dt_ms;
    if (g_ecu_busy || g_ecu_accum_ms < 800u) return;
    g_ecu_accum_ms = 0;
    if (cfw_job(ecu_job_work, ecu_job_done, 0) == 0) g_ecu_busy = 1;
}

static void publish_rows(void)
{
    const char *rows[3];
    if (g_visible) return;
    rows[0] = "Ouvrir Affichages Sport";
    rows[1] = g_tel.ecu_mode ? "Mode: Vehicule (ECU 0x12)" : "Mode: Simulation (IDEmu)";
    rows[2] = "Reinitialiser les pics";
    cfw_hmi_rows(rows, 3);
}

static void build_dial(DialObj *d, lv_obj_t *parent, int x, int y, int sz,
                       const char *title, int mn, int mx,
                       int z1_end, int z2_end, int total_ticks)
{
    d->mn = mn; d->mx = mx;
    d->slot = lv_obj_create(parent);
    lv_obj_set_pos(d->slot, x, y);
    lv_obj_set_size(d->slot, sz, sz + 24);
    lv_obj_set_style_bg_opa(d->slot, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(d->slot, 0, 0);
    lv_obj_set_style_pad_all(d->slot, 0, 0);
    lv_obj_clear_flag(d->slot, LV_OBJ_FLAG_SCROLLABLE);

    d->meter = lv_meter_create(d->slot);
    lv_obj_set_pos(d->meter, 0, 0);
    lv_obj_set_size(d->meter, sz, sz);
    lv_obj_set_style_radius(d->meter, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(d->meter, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(d->meter, 3, 0);
    lv_obj_set_style_pad_all(d->meter, 10, 0);
    lv_obj_set_style_text_font(d->meter, &lv_font_montserrat_14, LV_PART_TICKS);
    lv_obj_set_style_size(d->meter, 18, LV_PART_INDICATOR);

    d->scale = lv_meter_add_scale(d->meter);
    lv_meter_set_scale_ticks(d->meter, d->scale, total_ticks, 1, 7, cic_col(0x7C7A74u));
    lv_meter_set_scale_major_ticks(d->meter, d->scale, 4, 2, 13, cic_col(0xF0ECE2u), 13);
    lv_meter_set_scale_range(d->meter, d->scale, mn, mx, 250, 145);

    d->z1 = lv_meter_add_arc(d->meter, d->scale, 4, cic_col(CIC_OEM_THEMES[g_theme_idx].dial_accent), 0);
    lv_meter_set_indicator_start_value(d->meter, d->z1, mn);
    lv_meter_set_indicator_end_value(d->meter, d->z1, z1_end);

    d->z2 = lv_meter_add_arc(d->meter, d->scale, 4, cic_col(CIC_COL_WARN_AMBER), 0);
    lv_meter_set_indicator_start_value(d->meter, d->z2, z1_end);
    lv_meter_set_indicator_end_value(d->meter, d->z2, z2_end);

    d->z3 = lv_meter_add_arc(d->meter, d->scale, 4, cic_col(CIC_COL_RED), 0);
    lv_meter_set_indicator_start_value(d->meter, d->z3, z2_end);
    lv_meter_set_indicator_end_value(d->meter, d->z3, mx);

    d->needle = lv_meter_add_needle_line(d->meter, d->scale, 4, cic_col(CIC_COL_ORANGE), -16);
    lv_meter_set_indicator_value(d->meter, d->needle, mn);

    d->top_lbl  = cic_mk_label(d->slot, title, &lv_font_montserrat_14, CIC_OEM_THEMES[g_theme_idx].title_dim);
    lv_obj_align(d->top_lbl, LV_ALIGN_TOP_MID, 0, sz / 3 - 4);
    d->val_lbl  = cic_mk_label(d->slot, "--", &lv_font_montserrat_28, CIC_COL_TEXT_DAY);
    lv_obj_align(d->val_lbl, LV_ALIGN_TOP_MID, -14, sz - 76);
    d->unit_lbl = cic_mk_label(d->slot, "", &lv_font_montserrat_14, CIC_OEM_THEMES[g_theme_idx].title);
    lv_obj_align(d->unit_lbl, LV_ALIGN_TOP_MID, 38, sz - 66);
    d->peak_lbl = cic_mk_label(d->slot, "max --", &lv_font_montserrat_14, CIC_COL_MUTED_DAY);
    lv_obj_align(d->peak_lbl, LV_ALIGN_TOP_MID, 0, sz - 40);
}

static void update_power_scale(void)
{
    if (!g_d_power.meter || !g_d_power.scale) return;
    if (g_unit_kw) {
        g_d_power.mn = 0; g_d_power.mx = 240;
        lv_meter_set_scale_range(g_d_power.meter, g_d_power.scale, 0, 240, 250, 145);
        lv_meter_set_indicator_start_value(g_d_power.meter, g_d_power.z1, 0);
        lv_meter_set_indicator_end_value(g_d_power.meter, g_d_power.z1, 150);
        lv_meter_set_indicator_start_value(g_d_power.meter, g_d_power.z2, 150);
        lv_meter_set_indicator_end_value(g_d_power.meter, g_d_power.z2, 210);
        lv_meter_set_indicator_start_value(g_d_power.meter, g_d_power.z3, 210);
        lv_meter_set_indicator_end_value(g_d_power.meter, g_d_power.z3, 240);
    } else {
        g_d_power.mn = 0; g_d_power.mx = 320;
        lv_meter_set_scale_range(g_d_power.meter, g_d_power.scale, 0, 320, 250, 145);
        lv_meter_set_indicator_start_value(g_d_power.meter, g_d_power.z1, 0);
        lv_meter_set_indicator_end_value(g_d_power.meter, g_d_power.z1, 200);
        lv_meter_set_indicator_start_value(g_d_power.meter, g_d_power.z2, 200);
        lv_meter_set_indicator_end_value(g_d_power.meter, g_d_power.z2, 280);
        lv_meter_set_indicator_start_value(g_d_power.meter, g_d_power.z3, 280);
        lv_meter_set_indicator_end_value(g_d_power.meter, g_d_power.z3, 320);
    }
    lv_obj_invalidate(g_d_power.meter);
}

static void theme_one_dial(DialObj *d, const CicOemTheme *th, unsigned z1_col, unsigned z2_col, int do_inv)
{
    unsigned face_top = g_night_mode ? 0x15100Du : 0x1E1D1Au;
    unsigned face_bot = g_night_mode ? 0x050302u : 0x070706u;
    unsigned num_col  = g_night_mode ? CIC_COL_AMBER_TICK : 0xEAE6DCu;
    unsigned rim_col  = g_night_mode ? th->arc_mid : th->arc_mid;
    unsigned lbl_col  = g_night_mode ? CIC_COL_AMBER_DIM : th->title_dim;
    unsigned unit_col = g_night_mode ? CIC_COL_AMBER_NIGHT : th->title;
    unsigned pk_col   = g_night_mode ? 0xB86E42u : CIC_COL_MUTED_DAY;

    lv_obj_set_style_bg_color(d->meter, cic_col(face_top), 0);
    lv_obj_set_style_bg_grad_color(d->meter, cic_col(face_bot), 0);
    lv_obj_set_style_bg_grad_dir(d->meter, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_color(d->meter, cic_col(rim_col), 0);
    lv_obj_set_style_text_color(d->meter, cic_col(num_col), LV_PART_TICKS);
    lv_obj_set_style_bg_color(d->meter, cic_col(th->needle), LV_PART_INDICATOR);

    d->z1->type_data.arc.color = cic_col(z1_col);
    d->z2->type_data.arc.color = cic_col(z2_col);
    d->z3->type_data.arc.color = cic_col(CIC_COL_RED);
    d->needle->type_data.needle_line.color = cic_col(th->needle);

    lv_obj_set_style_text_color(d->top_lbl, cic_col(lbl_col), 0);
    lv_obj_set_style_text_color(d->unit_lbl, cic_col(unit_col), 0);
    lv_obj_set_style_text_color(d->peak_lbl, cic_col(pk_col), 0);
    if (do_inv) lv_obj_invalidate(d->meter);
}

static void update_options(void)
{
    const char *names[5] = { "Theme CIC", "Eclairage", "Unite puissance", "Source", "Reinitialiser pics" };
    const char *vals[5];
    vals[0] = CIC_OEM_THEMES[g_theme_idx].name;
    vals[1] = g_night_mode ? "Nuit Ambre" : "Jour";
    vals[2] = power_unit_str();
    vals[3] = g_tel.ecu_mode ? (g_tel.ecu_online ? "ECU 0x12 OK" : "ECU 0x12 (OFF)") : "Simulation";
    vals[4] = "MAX";
    cic_shell_update_options(&g_sh, g_options_open, g_opt_idx, names, vals, g_theme_idx, g_night_mode);
}

static void apply_theme(void)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[g_theme_idx];
    if (!g_opened) return;
    cic_shell_apply_theme(&g_sh, g_theme_idx, g_night_mode);
    theme_one_dial(&g_d_power,  th, th->dial_accent, CIC_COL_WARN_AMBER, g_view == 0);
    theme_one_dial(&g_d_torque, th, th->dial_accent, CIC_COL_WARN_AMBER, g_view == 0);
    theme_one_dial(&g_d_boost,  th, CIC_COL_BLUE,    th->dial_accent,    g_view == 1);
    theme_one_dial(&g_d_oil,    th, CIC_COL_BLUE,    th->dial_accent,    g_view == 1);
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_options();
    invalidate_cache();
}

static void apply_view(void)
{
    if (!g_opened) return;
    if (g_view == 0) {
        lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Affichages Sport");
        if (g_sh.split_title) lv_label_set_text(g_sh.split_title, "Donnees moteur");
        lv_obj_invalidate(g_d_power.meter);
        lv_obj_invalidate(g_d_torque.meter);
    } else {
        lv_obj_add_flag(w_view0, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Turbo & Thermique");
        if (g_sh.split_title) lv_label_set_text(g_sh.split_title, "Valeurs maximales");
        lv_obj_invalidate(g_d_boost.meter);
        lv_obj_invalidate(g_d_oil.meter);
    }
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    invalidate_cache();
}

static void update_ui(int force)
{
    Telemetry t;
    char buf[40], pk[40];
    int changed;
    unsigned main_txt;
    if (!g_opened || !g_visible) return;
    cic_shell_update_clock(&g_sh);

    cfw_lock(); t = g_tel; cfw_unlock();
    changed = force || t.valid != g_last_valid || g_view != g_last_view ||
              t.ecu_mode != g_last_mode || t.ecu_online != g_last_online || g_unit_kw != g_last_kw ||
              t.power_ch != g_last_power || t.torque_nm != g_last_torque || t.turbo_mbar != g_last_turbo ||
              t.oil_c != g_last_oil || t.coolant_c != g_last_cool || t.rpm != g_last_rpm ||
              t.batt_mv != g_last_batt || t.iat_c != g_last_iat;
    if (!changed) return;

    main_txt = g_night_mode ? CIC_COL_AMBER_NIGHT : CIC_COL_TEXT_DAY;
    if (g_sh.split_src) lv_label_set_text(g_sh.split_src, !t.ecu_mode ? "SIM" : (t.ecu_online ? "ECU" : "OFF"));

    if (t.valid) {
        int pv = fmt_power_val(t.power_ch), mpv = fmt_power_val(t.max_power_ch);
        int tc = t.turbo_mbar / 10, ta = tc < 0 ? -tc : tc;
        int mtc = t.max_turbo_mbar / 10, mta = mtc < 0 ? -mtc : mtc;
        int bd = t.batt_mv / 100, mbd = t.max_batt_mv / 100;
        int cool_t = t.coolant_c < 75 ? 1 : (t.coolant_c >= 105 ? 2 : 0);
        int oil_t  = t.oil_c < 70 ? 1 : (t.oil_c >= 120 ? 2 : 0);
        int iat_t  = t.iat_c < 15 ? 1 : (t.iat_c >= 55 ? 2 : 0);
        int bst_t  = t.turbo_mbar < 0 ? 1 : (t.turbo_mbar >= 1900 ? 2 : 0);
        int rpm_t  = t.rpm >= 5500 ? 2 : 0;
        int bat_t  = t.batt_mv < 11800 ? 2 : 0; /* Restrained metallic bar (no neon lime) */

        if (g_view == 0) {
            lv_meter_set_indicator_value(g_d_power.meter, g_d_power.needle, cic_clamp(pv, 0, g_unit_kw ? 240 : 320));
            snprintf(buf, sizeof buf, "%d", pv);
            lv_label_set_text(g_d_power.val_lbl, buf);
            lv_obj_set_style_text_color(g_d_power.val_lbl, cic_col(t.power_ch >= 270 ? CIC_TXT_ALERT : main_txt), 0);
            lv_label_set_text(g_d_power.unit_lbl, power_unit_str());
            snprintf(pk, sizeof pk, "max %d %s", mpv, power_unit_str());
            lv_label_set_text(g_d_power.peak_lbl, pk);

            lv_meter_set_indicator_value(g_d_torque.meter, g_d_torque.needle, cic_clamp(t.torque_nm, 0, 600));
            snprintf(buf, sizeof buf, "%d", t.torque_nm);
            lv_label_set_text(g_d_torque.val_lbl, buf);
            lv_obj_set_style_text_color(g_d_torque.val_lbl, cic_col(t.torque_nm >= 480 ? CIC_TXT_ALERT : main_txt), 0);
            lv_label_set_text(g_d_torque.unit_lbl, "Nm");
            snprintf(pk, sizeof pk, "max %d Nm", t.max_torque_nm);
            lv_label_set_text(g_d_torque.peak_lbl, pk);
        } else {
            lv_meter_set_indicator_value(g_d_boost.meter, g_d_boost.needle, cic_clamp(tc, -50, 250));
            snprintf(buf, sizeof buf, "%s%d.%02d", tc < 0 ? "-" : "+", ta / 100, ta % 100);
            lv_label_set_text(g_d_boost.val_lbl, buf);
            lv_obj_set_style_text_color(g_d_boost.val_lbl, cic_col(bst_t == 1 ? 0x8EC0EAu : (bst_t == 2 ? CIC_TXT_ALERT : main_txt)), 0);
            lv_label_set_text(g_d_boost.unit_lbl, "bar");
            snprintf(pk, sizeof pk, "max %s%d.%02d bar", mtc < 0 ? "-" : "+", mta / 100, mta % 100);
            lv_label_set_text(g_d_boost.peak_lbl, pk);

            lv_meter_set_indicator_value(g_d_oil.meter, g_d_oil.needle, cic_clamp(t.oil_c, 40, 160));
            snprintf(buf, sizeof buf, "%d", t.oil_c);
            lv_label_set_text(g_d_oil.val_lbl, buf);
            lv_obj_set_style_text_color(g_d_oil.val_lbl, cic_col(oil_t == 1 ? 0x8EC0EAu : (oil_t == 2 ? CIC_TXT_ALERT : main_txt)), 0);
            lv_label_set_text(g_d_oil.unit_lbl, "C");
            snprintf(pk, sizeof pk, "max %d C", t.max_oil_c);
            lv_label_set_text(g_d_oil.peak_lbl, pk);
        }

        if (g_view == 0) {
            snprintf(buf, sizeof buf, "%d C", t.coolant_c);
            cic_shell_set_split_row(&g_sh, 0, "Temp. Eau (LDR)", buf, "", t.coolant_c, 40, 120, cool_t, g_theme_idx, g_night_mode);
            snprintf(buf, sizeof buf, "%d C", t.oil_c);
            cic_shell_set_split_row(&g_sh, 1, "Temp. Huile", buf, "", t.oil_c, 40, 150, oil_t, g_theme_idx, g_night_mode);
            snprintf(buf, sizeof buf, "%s%d.%02d bar", tc < 0 ? "-" : "+", ta / 100, ta % 100);
            cic_shell_set_split_row(&g_sh, 2, "Pression Turbo", buf, "", tc, -50, 250, bst_t, g_theme_idx, g_night_mode);
            snprintf(buf, sizeof buf, "%d tr/m", t.rpm);
            cic_shell_set_split_row(&g_sh, 3, "Regime Moteur", buf, "", t.rpm, 0, 7000, rpm_t, g_theme_idx, g_night_mode);
            snprintf(buf, sizeof buf, "%d.%d V", bd / 10, bd % 10);
            cic_shell_set_split_row(&g_sh, 4, "Tension Batterie", buf, "", bd, 105, 155, bat_t, g_theme_idx, g_night_mode);
        } else {
            snprintf(buf, sizeof buf, "%d C", t.coolant_c); snprintf(pk, sizeof pk, "max %d C", t.max_coolant_c);
            cic_shell_set_split_row(&g_sh, 0, "Temp. Eau (LDR)", buf, pk, t.coolant_c, 40, 120, cool_t, g_theme_idx, g_night_mode);
            snprintf(buf, sizeof buf, "%d C", t.iat_c); snprintf(pk, sizeof pk, "max %d C", t.max_iat_c);
            cic_shell_set_split_row(&g_sh, 1, "Admission (IAT)", buf, pk, t.iat_c, 0, 90, iat_t, g_theme_idx, g_night_mode);
            snprintf(buf, sizeof buf, "%d %s", pv, power_unit_str()); snprintf(pk, sizeof pk, "max %d %s", mpv, power_unit_str());
            cic_shell_set_split_row(&g_sh, 2, "Puissance", buf, pk, pv, 0, g_unit_kw ? 240 : 320, t.power_ch >= 270 ? 2 : 0, g_theme_idx, g_night_mode);
            snprintf(buf, sizeof buf, "%d Nm", t.torque_nm); snprintf(pk, sizeof pk, "max %d Nm", t.max_torque_nm);
            cic_shell_set_split_row(&g_sh, 3, "Couple Moteur", buf, pk, t.torque_nm, 0, 600, t.torque_nm >= 480 ? 2 : 0, g_theme_idx, g_night_mode);
            snprintf(buf, sizeof buf, "%d.%d V", bd / 10, bd % 10); snprintf(pk, sizeof pk, "max %d.%d V", mbd / 10, mbd % 10);
            cic_shell_set_split_row(&g_sh, 4, "Tension Batterie", buf, pk, bd, 105, 155, bat_t, g_theme_idx, g_night_mode);
        }
    }
    if (g_options_open) update_options();
    g_last_valid = t.valid; g_last_view = g_view; g_last_mode = t.ecu_mode; g_last_online = t.ecu_online;
    g_last_kw = g_unit_kw; g_last_power = t.power_ch; g_last_torque = t.torque_nm; g_last_turbo = t.turbo_mbar;
    g_last_oil = t.oil_c; g_last_cool = t.coolant_c; g_last_rpm = t.rpm; g_last_batt = t.batt_mv; g_last_iat = t.iat_c;
}

static int cb_start(void)
{
    memset(&g_tel, 0, sizeof g_tel);
    g_tel.max_turbo_mbar = -500;
    g_theme_idx = CIC_DEFAULT_THEME;
    step_simulation(4600u);
    cfw_log("cic-sport-gauges 1.0.0 OEM started (theme=%s)", CIC_OEM_THEMES[g_theme_idx].name);
    publish_rows();
    return 0;
}

static void cb_stop(void) { cfw_log("cic-sport-gauges stopped"); }

static int cb_open(CicFwUi *ui, int width, int height)
{
    static const char *const tb[4] = { "SP", "TB", "RST", "OPT" };
    int dial_sz, dial_gap, d1_x, d2_x, d_y;
    (void)ui;
    if (cic_shell_create(&g_sh, width, height, tb, "Affichages Sport", "Donnees moteur") != 0) return -1;

    dial_sz = g_sh.wide ? 298 : 264;
    dial_gap = g_sh.wide ? 22 : 18;
    d1_x = (g_sh.zone_w - (dial_sz * 2 + dial_gap)) / 2;
    d2_x = d1_x + dial_sz + dial_gap;
    d_y = (g_sh.zone_h - (dial_sz + 14)) / 2;

    w_view0 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view0, g_sh.zone_x, g_sh.zone_y);
    lv_obj_set_size(w_view0, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view0, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(w_view0, 0, 0);
    lv_obj_set_style_pad_all(w_view0, 0, 0);
    lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_SCROLLABLE);
    build_dial(&g_d_power,  w_view0, d1_x, d_y, dial_sz, "PUISSANCE", 0, 320, 200, 280, 33);
    build_dial(&g_d_torque, w_view0, d2_x, d_y, dial_sz, "COUPLE",    0, 600, 360, 480, 25);

    w_view1 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view1, g_sh.zone_x, g_sh.zone_y);
    lv_obj_set_size(w_view1, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(w_view1, 0, 0);
    lv_obj_set_style_pad_all(w_view1, 0, 0);
    lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_SCROLLABLE);
    build_dial(&g_d_boost, w_view1, d1_x, d_y, dial_sz, "TURBO BOOST", -50, 250, 0, 190, 25);
    build_dial(&g_d_oil,   w_view1, d2_x, d_y, dial_sz, "TEMP. HUILE",  40, 160, 70, 120, 25);

    cic_shell_finalize_zorder(&g_sh, 0);
    g_opened = 1; g_visible = 1;
    update_power_scale();
    apply_theme();
    apply_view();
    update_ui(1);
    cfw_log("cic-sport-gauges OEM UI ready (%dx%d)", width, height);
    return 0;
}

static void cb_visible(int on)
{
    g_visible = on != 0;
    if (g_visible) update_ui(1);
    else { g_options_open = 0; publish_rows(); }
}

static void toggle_mode(void)
{
    cfw_lock();
    g_tel.ecu_mode = !g_tel.ecu_mode;
    if (g_tel.ecu_mode) { g_tel.ecu_online = 0; g_tel.valid = 0; }
    cfw_unlock();
    g_ecu_accum_ms = 800u;
    if (!g_tel.ecu_mode) step_simulation(200u);
    invalidate_cache();
    if (!g_visible) publish_rows();
    if (g_visible) { update_options(); update_ui(1); }
}

static void activate_option(void)
{
    if (g_opt_idx == 0) { g_theme_idx = (g_theme_idx + 1) % CIC_OEM_THEME_COUNT; apply_theme(); update_ui(1); }
    else if (g_opt_idx == 1) { g_night_mode = !g_night_mode; apply_theme(); update_ui(1); }
    else if (g_opt_idx == 2) { g_unit_kw = !g_unit_kw; update_power_scale(); invalidate_cache(); update_options(); update_ui(1); }
    else if (g_opt_idx == 3) toggle_mode();
    else if (g_opt_idx == 4) { reset_peaks(); update_ui(1); }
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
        else {
            g_tb_idx = (g_tb_idx + 1) % 4;
            if (g_tb_idx <= 1) { g_view = g_tb_idx; apply_view(); update_ui(1); }
            else cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 0, g_theme_idx, g_night_mode);
        }
        return 1;
    }
    if (k->key == CICFW_KEY_CCW || k->key == CICFW_KEY_UP) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 4) % 5; update_options(); }
        else {
            g_tb_idx = (g_tb_idx + 3) % 4;
            if (g_tb_idx <= 1) { g_view = g_tb_idx; apply_view(); update_ui(1); }
            else cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 0, g_theme_idx, g_night_mode);
        }
        return 1;
    }
    if (k->key == CICFW_KEY_RIGHT) {
        if (!g_options_open) { g_options_open = 1; update_options(); cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 1, g_theme_idx, g_night_mode); }
        return 1;
    }
    if (k->key == CICFW_KEY_LEFT) {
        if (g_options_open) { g_options_open = 0; update_options(); cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 0, g_theme_idx, g_night_mode); }
        else { g_view = !g_view; g_tb_idx = g_view; apply_view(); update_ui(1); }
        return 1;
    }
    if (k->key == CICFW_KEY_PUSH) {
        if (g_options_open) activate_option();
        else if (g_tb_idx <= 1) { g_unit_kw = !g_unit_kw; update_power_scale(); invalidate_cache(); update_ui(1); }
        else if (g_tb_idx == 2) { reset_peaks(); update_ui(1); }
        else { g_options_open = 1; update_options(); cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, 1, g_theme_idx, g_night_mode); }
        return 1;
    }
    return 0;
}

static void cb_select(int row)
{
    if (row == 0) cfw_hmi_fullscreen(1);
    else if (row == 1) toggle_mode();
    else if (row == 2) { reset_peaks(); cfw_hmi_notice("Pics reinitialises", 2500, 0); }
}

static void cb_tick(uint32_t elapsed_ms)
{
    if (!g_tel.ecu_mode) step_simulation(elapsed_ms);
    else maybe_poll_ecu(elapsed_ms);
    g_ui_accum_ms += elapsed_ms;
    if (g_visible && g_ui_accum_ms >= 150u) { g_ui_accum_ms = 0; update_ui(0); }
}

static const CfwApp app = {
    .abi = CFW_APP_ABI, .struct_size = sizeof(CfwApp),
    .flags = CFW_APP_OWN_UI | CFW_APP_BACKGROUND, .contract = CICFW_UI_CONTRACT,
    .start = cb_start, .stop = cb_stop, .open = cb_open,
    .visible = cb_visible, .key = cb_key, .tick = cb_tick, .select = cb_select,
};

const CfwApp *cfw_app_query(void) { return &app; }
