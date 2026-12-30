/*
 * cic-logs — Authentic BMW CIC Fuel Log & Driving Log (R05)
 * Borderless hairline BMW list rows, direct medallion-to-row #E84210 connector,
 * default Multimedia (Champagne) theme matching CD/Multimedia menu.
 */
#include "cic_oem_ui.h"

#define MAX_FUEL  12
#define MAX_TRIPS 8

typedef struct FuelEntry { int odo_km, liters_d, price_c, cons_d; } FuelEntry;
typedef struct TripEntry { int dur_s, dist_d, avg_kmh, vmax_kmh, cons_d; } TripEntry;

static CicOemShell g_sh;
static int g_visible = 0, g_opened = 0;
static int g_view = 0, g_tb_idx = 0, g_sel_row = 0;
static int g_options_open = 0, g_opt_idx = 0;
static int g_theme_idx = CIC_DEFAULT_THEME, g_night_mode = 0;
static int g_usb_status = 0;

static FuelEntry g_fuel[MAX_FUEL];
static int g_fuel_n = 0;
static TripEntry g_trips[MAX_TRIPS];
static int g_trip_n = 0;
static uint32_t g_trip_ms = 0;
static int g_trip_dist_d = 0, g_trip_vmax = 132;
static int g_add_open = 0, g_add_field = 0;
static int g_add_liters_d = 500, g_add_price_c = 179, g_add_km_delta = 650;
static uint32_t g_ui_accum = 0;

static lv_obj_t *w_view0, *w_view1;
static lv_obj_t *w_fuel_hdr, *w_fuel_row[5], *w_fuel_l[5], *w_fuel_r[5];
static lv_obj_t *w_trip_hdr, *w_trip_row[4], *w_trip_lbl[4];
static lv_obj_t *w_add_box, *w_add_row[4], *w_add_k[4], *w_add_v[4];

static inline int idiv_s(int a, int b) { return b != 0 ? (int)((double)a / (double)b) : 0; }

static void save_csvs(void)
{
    char buf[1024];
    int i, off = 0;
    off += snprintf(buf + off, sizeof(buf) - (size_t)off, "odo_km,liters,price_eur,l_per_100\n");
    for (i = 0; i < g_fuel_n && off < (int)sizeof(buf) - 64; ++i)
        off += snprintf(buf + off, sizeof(buf) - (size_t)off, "%d,%d.%d,%d.%02d,%d.%d\n",
                        g_fuel[i].odo_km, g_fuel[i].liters_d / 10, g_fuel[i].liters_d % 10,
                        g_fuel[i].price_c / 100, g_fuel[i].price_c % 100,
                        g_fuel[i].cons_d / 10, g_fuel[i].cons_d % 10);
    cfw_file_write(CFW_DATA, "fuel_log.csv", buf, (uint32_t)off);
    off = 0;
    off += snprintf(buf + off, sizeof(buf) - (size_t)off, "dur_s,dist_km,avg_kmh,vmax_kmh,l_per_100\n");
    for (i = 0; i < g_trip_n && off < (int)sizeof(buf) - 64; ++i)
        off += snprintf(buf + off, sizeof(buf) - (size_t)off, "%d,%d.%d,%d,%d,%d.%d\n",
                        g_trips[i].dur_s, g_trips[i].dist_d / 10, g_trips[i].dist_d % 10,
                        g_trips[i].avg_kmh, g_trips[i].vmax_kmh,
                        g_trips[i].cons_d / 10, g_trips[i].cons_d % 10);
    cfw_file_write(CFW_DATA, "trip_log.csv", buf, (uint32_t)off);
}

static void export_usb(void)
{
    char buf[1024]; long n1, n2; int ok1 = 0, ok2 = 0;
    save_csvs();
    n1 = cfw_file_read(CFW_DATA, "fuel_log.csv", 0, buf, sizeof buf);
    if (n1 > 0 && cfw_file_write(CFW_USB, "fuel_log.csv", buf, (uint32_t)n1) == 0) ok1 = 1;
    n2 = cfw_file_read(CFW_DATA, "trip_log.csv", 0, buf, sizeof buf);
    if (n2 > 0 && cfw_file_write(CFW_USB, "trip_log.csv", buf, (uint32_t)n2) == 0) ok2 = 1;
    g_usb_status = (ok1 && ok2) ? 1 : -1;
}

static void seed_samples(void)
{
    g_fuel_n = 3;
    g_fuel[0] = (FuelEntry){ 148420, 524, 178, 72 };
    g_fuel[1] = (FuelEntry){ 147690, 548, 181, 74 };
    g_fuel[2] = (FuelEntry){ 146950, 512, 176, 69 };
    g_trip_n = 3;
    g_trips[0] = (TripEntry){ 2520, 482, 69, 134, 68 };
    g_trips[1] = (TripEntry){ 5400, 1185, 79, 146, 65 };
    g_trips[2] = (TripEntry){ 1380, 142, 37, 74, 84 };
    save_csvs();
}

static void add_fuel_entry(void)
{
    int i, last_odo = g_fuel_n > 0 ? g_fuel[0].odo_km : 148000;
    int cons_d = g_add_km_delta > 0 ? idiv_s(g_add_liters_d * 100, g_add_km_delta) : 70;
    if (g_fuel_n < MAX_FUEL) g_fuel_n++;
    for (i = g_fuel_n - 1; i > 0; --i) g_fuel[i] = g_fuel[i - 1];
    g_fuel[0] = (FuelEntry){ last_odo + g_add_km_delta, g_add_liters_d, g_add_price_c, cic_clamp(cons_d, 20, 250) };
    save_csvs();
}

static void close_current_trip(void)
{
    int i, dur_s = (int)(g_trip_ms / 1000u), avg = dur_s > 0 ? idiv_s(g_trip_dist_d * 360, dur_s) : 0;
    if (g_trip_n < MAX_TRIPS) g_trip_n++;
    for (i = g_trip_n - 1; i > 0; --i) g_trips[i] = g_trips[i - 1];
    g_trips[0] = (TripEntry){ dur_s > 0 ? dur_s : 1, g_trip_dist_d, cic_clamp(avg, 0, 260), g_trip_vmax, 69 };
    g_trip_ms = 0; g_trip_dist_d = 0; save_csvs();
}

static void publish_rows(void)
{
    const char *rows[2];
    if (g_visible) return;
    rows[0] = "Ouvrir Fuel - Trips"; rows[1] = "Exporter CSV sur USB";
    cfw_hmi_rows(rows, 2);
}

static void update_options(void)
{
    const char *names[5] = { "Theme CIC", "Eclairage", "Ajouter un plein", "Export CSV USB", "Nouveau trajet" };
    const char *vals[5];
    vals[0] = CIC_OEM_THEMES[g_theme_idx].name;
    vals[1] = g_night_mode ? "Nuit Ambre" : "Jour";
    vals[2] = "Ouvrir";
    vals[3] = g_usb_status == 1 ? "Exporte OK" : (g_usb_status == -1 ? "USB absent" : "Exporter");
    vals[4] = "Archiver";
    cic_shell_update_options(&g_sh, g_options_open, g_opt_idx, names, vals, g_theme_idx, g_night_mode);
}

static void update_ui(void);
static void apply_theme(void)
{
    if (!g_opened) return;
    cic_shell_apply_theme(&g_sh, g_theme_idx, g_night_mode);
    lv_obj_set_style_text_color(w_fuel_hdr, cic_col(g_night_mode ? CIC_COL_AMBER_NIGHT : CIC_OEM_THEMES[g_theme_idx].title), 0);
    lv_obj_set_style_text_color(w_trip_hdr, cic_col(g_night_mode ? CIC_COL_AMBER_NIGHT : CIC_OEM_THEMES[g_theme_idx].title), 0);
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_options();
    update_ui();
}

static void apply_view(void)
{
    g_sel_row = 0;
    if (!g_opened) return;
    if (g_view == 0) {
        lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Carnet Pleins");
    } else {
        lv_obj_add_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Journal Trajets");
    }
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_ui();
}

static void update_add_box(void)
{
    const char *ks[4] = { "Litres", "Prix / L", "Distance", "Action" };
    char vs[4][32]; int i;
    if (!g_add_open) { lv_obj_add_flag(w_add_box, LV_OBJ_FLAG_HIDDEN); return; }
    lv_obj_clear_flag(w_add_box, LV_OBJ_FLAG_HIDDEN);
    snprintf(vs[0], sizeof vs[0], "%d.%d L", g_add_liters_d / 10, g_add_liters_d % 10);
    snprintf(vs[1], sizeof vs[1], "%d.%02d EUR", g_add_price_c / 100, g_add_price_c % 100);
    snprintf(vs[2], sizeof vs[2], "%d km", g_add_km_delta);
    snprintf(vs[3], sizeof vs[3], "Enregistrer");
    for (i = 0; i < 4; ++i) {
        cic_oem_style_row(w_add_row[i], i == g_add_field, g_theme_idx);
        lv_label_set_text(w_add_k[i], ks[i]);
        lv_label_set_text(w_add_v[i], vs[i]);
    }
}

static void update_ui(void)
{
    int i, sum_cons = 0, sum_cost_100 = 0;
    char buf[96], rbuf[48];
    unsigned main_txt = g_night_mode ? CIC_COL_AMBER_NIGHT : CIC_COL_TEXT_DAY;
    if (!g_opened || !g_visible) return;
    cic_shell_update_clock(&g_sh);
    if (g_sh.split_src) lv_label_set_text(g_sh.split_src, g_usb_status == 1 ? "USB" : "CSV");

    for (i = 0; i < g_fuel_n; ++i) { sum_cons += g_fuel[i].cons_d; sum_cost_100 += (g_fuel[i].cons_d * g_fuel[i].price_c) / 10; }
    {
        int avg_cons = g_fuel_n > 0 ? idiv_s(sum_cons, g_fuel_n) : 0;
        int avg_cost = g_fuel_n > 0 ? idiv_s(sum_cost_100, g_fuel_n) : 0;
        int last_tot = g_fuel_n > 0 ? (g_fuel[0].liters_d * g_fuel[0].price_c) / 10 : 0;
        snprintf(buf, sizeof buf, "%d pleins enregistres  -  Moy: %d.%d L/100km", g_fuel_n, avg_cons / 10, avg_cons % 10);
        lv_label_set_text(w_fuel_hdr, buf);

        for (i = 0; i < 5; ++i) {
            if (i < g_fuel_n) {
                int f = (g_view == 0 && !g_options_open && !g_add_open && i == g_sel_row);
                int tot_c = (g_fuel[i].liters_d * g_fuel[i].price_c) / 10;
                lv_obj_clear_flag(w_fuel_row[i], LV_OBJ_FLAG_HIDDEN);
                cic_oem_style_row(w_fuel_row[i], f, g_theme_idx);
                snprintf(buf, sizeof buf, "%d km  |  %d.%d L @ %d.%02d EUR", g_fuel[i].odo_km, g_fuel[i].liters_d / 10, g_fuel[i].liters_d % 10, g_fuel[i].price_c / 100, g_fuel[i].price_c % 100);
                snprintf(rbuf, sizeof rbuf, "%d.%d L/100   %d.%02d EUR", g_fuel[i].cons_d / 10, g_fuel[i].cons_d % 10, tot_c / 100, tot_c % 100);
                lv_label_set_text(w_fuel_l[i], buf); lv_label_set_text(w_fuel_r[i], rbuf);
                lv_obj_set_style_text_color(w_fuel_l[i], cic_col(f ? 0xFFFFFFu : main_txt), 0);
                lv_obj_set_style_text_color(w_fuel_r[i], cic_col(f ? CIC_OEM_THEMES[g_theme_idx].title : CIC_COL_MUTED_DAY), 0);
            } else lv_obj_add_flag(w_fuel_row[i], LV_OBJ_FLAG_HIDDEN);
        }

        {
            uint32_t ts = g_trip_ms / 1000u;
            int avg = ts > 0 ? idiv_s(g_trip_dist_d * 360, (int)ts) : 0;
            snprintf(buf, sizeof buf, "Trajet actif:  %um%02us  |  %d.%d km  |  Moy %d km/h", (unsigned)(ts / 60u), (unsigned)(ts % 60u), g_trip_dist_d / 10, g_trip_dist_d % 10, avg);
            lv_label_set_text(w_trip_hdr, buf);
        }
        for (i = 0; i < 4; ++i) {
            if (i < g_trip_n) {
                int f = (g_view == 1 && !g_options_open && !g_add_open && i == g_sel_row);
                lv_obj_clear_flag(w_trip_row[i], LV_OBJ_FLAG_HIDDEN);
                cic_oem_style_row(w_trip_row[i], f, g_theme_idx);
                snprintf(buf, sizeof buf, "%d min  |  %d.%d km  |  Moy %d / Vmax %d km/h  |  %d.%d L/100",
                         g_trips[i].dur_s / 60, g_trips[i].dist_d / 10, g_trips[i].dist_d % 10,
                         g_trips[i].avg_kmh, g_trips[i].vmax_kmh, g_trips[i].cons_d / 10, g_trips[i].cons_d % 10);
                lv_label_set_text(w_trip_lbl[i], buf);
                lv_obj_set_style_text_color(w_trip_lbl[i], cic_col(f ? 0xFFFFFFu : main_txt), 0);
            } else lv_obj_add_flag(w_trip_row[i], LV_OBJ_FLAG_HIDDEN);
        }

        if (!g_options_open && !g_add_open) {
            int ry = g_sh.zone_y + 56 + g_sel_row * 68 + 31;
            cic_shell_point_connector(&g_sh, g_sh.zone_x + 8, ry, 1);
        }

        snprintf(buf, sizeof buf, "%d.%d L/100", avg_cons / 10, avg_cons % 10);
        cic_shell_set_split_row(&g_sh, 0, "Conso moyenne", buf, "", avg_cons, 30, 140, 0, g_theme_idx, g_night_mode);
        snprintf(buf, sizeof buf, "%d.%02d EUR", last_tot / 100, last_tot % 100);
        cic_shell_set_split_row(&g_sh, 1, "Dernier plein", buf, "", last_tot / 100, 0, 140, 0, g_theme_idx, g_night_mode);
        snprintf(buf, sizeof buf, "%d.%02d EUR", avg_cost / 100, avg_cost % 100);
        cic_shell_set_split_row(&g_sh, 2, "Cout / 100 km", buf, "", avg_cost / 10, 50, 250, 0, g_theme_idx, g_night_mode);
        snprintf(buf, sizeof buf, "%d.%d km", g_trip_dist_d / 10, g_trip_dist_d % 10);
        cic_shell_set_split_row(&g_sh, 3, "Trajet en cours", buf, "", g_trip_dist_d, 0, 500, 0, g_theme_idx, g_night_mode);
        cic_shell_set_split_row(&g_sh, 4, "Statut USB", g_usb_status == 1 ? "Exporte OK" : (g_usb_status == -1 ? "Absent" : "Pret"),
                                "Export CSV", g_usb_status == 1 ? 100 : (g_usb_status == -1 ? 10 : 50), 0, 100,
                                g_usb_status == -1 ? 2 : 0, g_theme_idx, g_night_mode);
    }
    update_add_box();
    if (g_options_open) update_options();
}

static int cb_start(void) { seed_samples(); g_trip_ms = 185000u; g_trip_dist_d = 34; cfw_log("cic-logs 1.0.0 started"); publish_rows(); return 0; }
static void cb_stop(void) { cfw_log("cic-logs stopped"); }

static int cb_open(CicFwUi *ui, int width, int height)
{
    static const char *const tb[4] = { "PLN", "TRJ", "ADD", "OPT" };
    int i, w;
    (void)ui;
    if (cic_shell_create(&g_sh, width, height, tb, "Carnet Pleins", "Moyennes") != 0) return -1;
    w = g_sh.zone_w - 16;

    w_view0 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view0, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view0, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view0, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view0, 0, 0);
    lv_obj_set_style_pad_all(w_view0, 0, 0); lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_SCROLLABLE);
    w_fuel_hdr = cic_mk_label(w_view0, "", &lv_font_montserrat_20, CIC_OEM_THEMES[g_theme_idx].title);
    lv_obj_set_pos(w_fuel_hdr, 12, 16);
    for (i = 0; i < 5; ++i) {
        w_fuel_row[i] = lv_obj_create(w_view0);
        lv_obj_set_pos(w_fuel_row[i], 8, 56 + i * 68); lv_obj_set_size(w_fuel_row[i], w, 62);
        w_fuel_l[i] = cic_mk_label(w_fuel_row[i], "", &lv_font_montserrat_14, CIC_COL_TEXT_DAY);
        lv_obj_align(w_fuel_l[i], LV_ALIGN_LEFT_MID, 14, 0);
        w_fuel_r[i] = cic_mk_label(w_fuel_row[i], "", &lv_font_montserrat_14, CIC_COL_MUTED_DAY);
        lv_obj_align(w_fuel_r[i], LV_ALIGN_RIGHT_MID, -14, 0);
    }

    w_view1 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view1, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view1, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view1, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view1, 0, 0);
    lv_obj_set_style_pad_all(w_view1, 0, 0); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_SCROLLABLE);
    w_trip_hdr = cic_mk_label(w_view1, "", &lv_font_montserrat_20, CIC_OEM_THEMES[g_theme_idx].title);
    lv_obj_set_pos(w_trip_hdr, 12, 16);
    for (i = 0; i < 4; ++i) {
        w_trip_row[i] = lv_obj_create(w_view1);
        lv_obj_set_pos(w_trip_row[i], 8, 56 + i * 68); lv_obj_set_size(w_trip_row[i], w, 62);
        w_trip_lbl[i] = cic_mk_label(w_trip_row[i], "", &lv_font_montserrat_14, CIC_COL_TEXT_DAY);
        lv_obj_align(w_trip_lbl[i], LV_ALIGN_LEFT_MID, 14, 0);
    }

    w_add_box = lv_obj_create(g_sh.scr);
    lv_obj_set_size(w_add_box, 420, 290);
    lv_obj_align(w_add_box, LV_ALIGN_CENTER, -120, 12);
    cic_style_flat(w_add_box, 0x141312u, 0x0A0908u, 2, CIC_COL_ORANGE, 2);
    cic_mk_label(w_add_box, "Ajouter un plein (PUSH = + / Sauver)", &lv_font_montserrat_14, 0xFF9668u);
    lv_obj_set_pos(lv_obj_get_child(w_add_box, 0), 16, 12);
    for (i = 0; i < 4; ++i) {
        w_add_row[i] = lv_obj_create(w_add_box);
        lv_obj_set_pos(w_add_row[i], 14, 44 + i * 58); lv_obj_set_size(w_add_row[i], 392, 50);
        w_add_k[i] = cic_mk_label(w_add_row[i], "", &lv_font_montserrat_14, CIC_COL_MUTED_DAY);
        lv_obj_align(w_add_k[i], LV_ALIGN_LEFT_MID, 14, 0);
        w_add_v[i] = cic_mk_label(w_add_row[i], "", &lv_font_montserrat_20, 0xFFFFFFu);
        lv_obj_align(w_add_v[i], LV_ALIGN_RIGHT_MID, -14, 0);
    }
    lv_obj_add_flag(w_add_box, LV_OBJ_FLAG_HIDDEN);

    cic_shell_finalize_zorder(&g_sh, 0);
    g_opened = 1; g_visible = 1;
    apply_theme(); apply_view();
    return 0;
}

static void cb_visible(int on) { g_visible = on != 0; if (g_visible) update_ui(); else { g_options_open = 0; g_add_open = 0; publish_rows(); } }

static void activate_option(void)
{
    if (g_opt_idx == 0) { g_theme_idx = (g_theme_idx + 1) % CIC_OEM_THEME_COUNT; apply_theme(); }
    else if (g_opt_idx == 1) { g_night_mode = !g_night_mode; apply_theme(); }
    else if (g_opt_idx == 2) { g_options_open = 0; g_add_open = 1; g_add_field = 0; update_ui(); }
    else if (g_opt_idx == 3) { export_usb(); update_options(); update_ui(); }
    else if (g_opt_idx == 4) { close_current_trip(); update_ui(); }
}

static int cb_key(const CicFwKeyEventV1 *k)
{
    int mx_rows = g_view == 0 ? (g_fuel_n > 0 ? (g_fuel_n > 5 ? 5 : g_fuel_n) : 1) : (g_trip_n > 0 ? (g_trip_n > 4 ? 4 : g_trip_n) : 1);
    if (!k || !k->pressed) return 0;
    if (g_add_open) {
        if (k->key == CICFW_KEY_BACK) { g_add_open = 0; update_ui(); return 1; }
        if (k->key == CICFW_KEY_CW || k->key == CICFW_KEY_DOWN) { g_add_field = (g_add_field + 1) % 4; update_add_box(); return 1; }
        if (k->key == CICFW_KEY_CCW || k->key == CICFW_KEY_UP) { g_add_field = (g_add_field + 3) % 4; update_add_box(); return 1; }
        if (k->key == CICFW_KEY_PUSH || k->key == CICFW_KEY_RIGHT) {
            if (g_add_field == 0) g_add_liters_d = g_add_liters_d >= 900 ? 150 : g_add_liters_d + 25;
            else if (g_add_field == 1) g_add_price_c = g_add_price_c >= 260 ? 135 : g_add_price_c + 2;
            else if (g_add_field == 2) g_add_km_delta = g_add_km_delta >= 1200 ? 150 : g_add_km_delta + 50;
            else { add_fuel_entry(); g_add_open = 0; }
            update_ui(); return 1;
        }
        return 1;
    }
    if (k->key == CICFW_KEY_BACK) {
        if (g_options_open) { g_options_open = 0; update_options(); update_ui(); return 1; }
        cfw_hmi_fullscreen(0); return 1;
    }
    if (k->key == CICFW_KEY_CW || k->key == CICFW_KEY_DOWN) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 1) % 5; update_options(); }
        else { g_sel_row++; if (g_sel_row >= mx_rows) g_sel_row = 0; update_ui(); }
        return 1;
    }
    if (k->key == CICFW_KEY_CCW || k->key == CICFW_KEY_UP) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 4) % 5; update_options(); }
        else { g_sel_row--; if (g_sel_row < 0) g_sel_row = mx_rows - 1; update_ui(); }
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
        else { g_view = !g_view; g_tb_idx = g_view; apply_view(); }
        return 1;
    }
    return 0;
}

static void cb_select(int row)
{
    if (row == 0) cfw_hmi_fullscreen(1);
    else if (row == 1) { export_usb(); cfw_hmi_notice(g_usb_status == 1 ? "CSV exporte sur USB" : "Cle USB absente", 2500, 0); }
}

static void cb_tick(uint32_t elapsed_ms)
{
    g_trip_ms += elapsed_ms; g_ui_accum += elapsed_ms;
    if (g_ui_accum >= 1000u) { g_ui_accum = 0; if ((g_trip_ms / 1000u) % 5u == 0u) g_trip_dist_d++; if (g_visible) update_ui(); }
}

static const CfwApp app = {
    .abi = CFW_APP_ABI, .struct_size = sizeof(CfwApp),
    .flags = CFW_APP_OWN_UI | CFW_APP_BACKGROUND, .contract = CICFW_UI_CONTRACT,
    .start = cb_start, .stop = cb_stop, .open = cb_open,
    .visible = cb_visible, .key = cb_key, .tick = cb_tick, .select = cb_select,
};
const CfwApp *cfw_app_query(void) { return &app; }
