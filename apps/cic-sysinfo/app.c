/*
 * cic-sysinfo — Authentic BMW CIC System Information (R02)
 * Borderless hairline BMW list rows, direct medallion-to-row #E84210 connector,
 * default Multimedia (Champagne) theme matching CD/Multimedia menu.
 */
#include "cic_oem_ui.h"

static CicOemShell g_sh;
static int g_visible = 0, g_opened = 0;
static int g_view = 0, g_tb_idx = 0, g_sel_row = 0;
static int g_options_open = 0, g_opt_idx = 0;
static int g_theme_idx = CIC_DEFAULT_THEME, g_night_mode = 0;
static int g_busy = 0, g_car_ok = -1, g_data_ok = -1, g_usb_ok = -1;
static unsigned g_car_nrc = 0;
static char g_car_note[32] = "Non teste";
static uint32_t g_hmi_caps = 0, g_ui_accum = 0;

static lv_obj_t *w_view0, *w_view1;
static lv_obj_t *w_r0_row[6], *w_r0_k[6], *w_r0_v[6];
static lv_obj_t *w_r1_row[6], *w_r1_k[6], *w_r1_v[6];

static int g_job_car_ok = 0, g_job_data_ok = 0, g_job_usb_ok = 0;
static unsigned g_job_car_nrc = 0;
static char g_job_car_note[32];

static void probe_work(void *unused)
{
    CfwCarReply rep;
    const char *test_str = "cic-sysinfo-ok";
    char rbuf[32];
    int rc;
    (void)unused;
    memset(&rep, 0, sizeof rep);
    rc = cfw_car_ready(&rep);
    g_job_car_ok = (rc == 0) ? 1 : 0;
    g_job_car_nrc = rep.nrc;
    if (rep.size > 0) {
        uint32_t n = rep.size < 31u ? rep.size : 31u;
        memcpy(g_job_car_note, rep.bytes, n); g_job_car_note[n] = '\0';
    } else snprintf(g_job_car_note, sizeof g_job_car_note, "%s", rc == 0 ? "Repond" : "Hors ligne");

    g_job_data_ok = 0;
    if (cfw_file_write(CFW_DATA, "probe.tmp", test_str, (uint32_t)strlen(test_str)) == 0) {
        long sz = cfw_file_read(CFW_DATA, "probe.tmp", 0, rbuf, sizeof(rbuf) - 1);
        if (sz == (long)strlen(test_str)) { rbuf[sz] = '\0'; if (strcmp(rbuf, test_str) == 0) g_job_data_ok = 1; }
        cfw_file_remove(CFW_DATA, "probe.tmp");
    }
    g_job_usb_ok = (cfw_file_write(CFW_USB, "usb_probe.tmp", "1", 1) == 0) ? 1 : 0;
    if (g_job_usb_ok) cfw_file_remove(CFW_USB, "usb_probe.tmp");
}

static void update_ui(void);
static void probe_done(void *unused)
{
    (void)unused; g_busy = 0;
    cfw_lock();
    g_car_ok = g_job_car_ok; g_car_nrc = g_job_car_nrc;
    snprintf(g_car_note, sizeof g_car_note, "%s", g_job_car_note);
    g_data_ok = g_job_data_ok; g_usb_ok = g_job_usb_ok;
    cfw_unlock();
    if (g_visible) update_ui();
}

static void trigger_probe(void)
{
    if (g_busy) return;
    if (cfw_job(probe_work, probe_done, 0) == 0) { g_busy = 1; if (g_visible) update_ui(); }
}

static void publish_rows(void)
{
    const char *rows[2];
    if (g_visible) return;
    rows[0] = "Ouvrir System Info";
    rows[1] = "Tester Bus & Stockage";
    cfw_hmi_rows(rows, 2);
}

static void build_list(lv_obj_t *parent, lv_obj_t *row[6], lv_obj_t *kl[6], lv_obj_t *vl[6])
{
    int i, w = g_sh.zone_w - 16;
    for (i = 0; i < 6; ++i) {
        row[i] = lv_obj_create(parent);
        lv_obj_set_pos(row[i], 8, 12 + i * 67);
        lv_obj_set_size(row[i], w, 62);
        kl[i] = cic_mk_label(row[i], "", &lv_font_montserrat_14, CIC_COL_MUTED_DAY);
        lv_obj_align(kl[i], LV_ALIGN_LEFT_MID, 16, 0);
        vl[i] = cic_mk_label(row[i], "", &lv_font_montserrat_20, CIC_COL_TEXT_DAY);
        lv_obj_align(vl[i], LV_ALIGN_RIGHT_MID, -16, 0);
    }
}

static void update_options(void)
{
    const char *names[5] = { "Theme CIC", "Eclairage", "Vue active", "Relancer test bus", "Version module" };
    const char *vals[5];
    vals[0] = CIC_OEM_THEMES[g_theme_idx].name;
    vals[1] = g_night_mode ? "Nuit Ambre" : "Jour";
    vals[2] = g_view == 0 ? "Systeme CIC" : "Bus & Stockage";
    vals[3] = g_busy ? "En cours..." : "Tester";
    vals[4] = "v1.0.0";
    cic_shell_update_options(&g_sh, g_options_open, g_opt_idx, names, vals, g_theme_idx, g_night_mode);
}

static void apply_theme(void)
{
    if (!g_opened) return;
    cic_shell_apply_theme(&g_sh, g_theme_idx, g_night_mode);
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_options();
    update_ui();
}

static void apply_view(void)
{
    if (!g_opened) return;
    if (g_view == 0) {
        lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Systeme CIC");
        if (g_sh.split_title) lv_label_set_text(g_sh.split_title, "Etat global");
    } else {
        lv_obj_add_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Bus & Stockage");
        if (g_sh.split_title) lv_label_set_text(g_sh.split_title, "Diagnostic");
    }
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_ui();
}

static int count_caps(uint32_t m) { int c = 0, i; for (i = 0; i < 9; ++i) if (m & (1u << i)) c++; return c; }

static void update_ui(void)
{
    char buf[48], caps_buf[40];
    uint32_t up_s = cfw_time_ms() / 1000u;
    int i, caps_n;
    unsigned main_txt = g_night_mode ? CIC_COL_AMBER_NIGHT : CIC_COL_TEXT_DAY;
    unsigned lbl_c    = g_night_mode ? CIC_COL_AMBER_DIM   : CIC_COL_MUTED_DAY;
    if (!g_opened || !g_visible) return;
    cic_shell_update_clock(&g_sh);
    g_hmi_caps = cfw_hmi_features();
    caps_n = count_caps(g_hmi_caps);
    if (g_sh.split_src) lv_label_set_text(g_sh.split_src, g_car_ok == 1 ? "BUS" : (g_busy ? "..." : "SYS"));

    /* Style borderless hairline rows & focus */
    for (i = 0; i < 6; ++i) {
        int f0 = (g_view == 0 && !g_options_open && i == g_sel_row);
        int f1 = (g_view == 1 && !g_options_open && i == g_sel_row);
        cic_oem_style_row(w_r0_row[i], f0, g_theme_idx);
        cic_oem_style_row(w_r1_row[i], f1, g_theme_idx);
        lv_obj_set_style_text_color(w_r0_k[i], cic_col(f0 ? 0xE6E4DEu : lbl_c), 0);
        lv_obj_set_style_text_color(w_r1_k[i], cic_col(f1 ? 0xE6E4DEu : lbl_c), 0);
    }

    /* Direct medallion-to-row #E84210 connector */
    if (!g_options_open) {
        int row_cy = g_sh.zone_y + 12 + g_sel_row * 67 + 31;
        cic_shell_point_connector(&g_sh, g_sh.zone_x + 8, row_cy, 1);
    }

    lv_label_set_text(w_r0_k[0], "Unite centrale");     lv_label_set_text(w_r0_v[0], "BMW CIC High (C1A)");
    lv_label_set_text(w_r0_k[1], "Framework plugins");  lv_label_set_text(w_r0_v[1], "CFW v0.12.4 (API V1)");
    lv_label_set_text(w_r0_k[2], "Resolution active");
    snprintf(buf, sizeof buf, "%dx%d (%s)", g_sh.w, g_sh.h, g_sh.wide ? "Wide 10.25/8.8" : "Standard");
    lv_label_set_text(w_r0_v[2], buf);
    lv_label_set_text(w_r0_k[3], "Codage REMOTE_HMI");  lv_label_set_text(w_r0_v[3], (g_hmi_caps & CICFW_HOST_CAP_HMI_PAGE) ? "ACTIF (vAKTIV)" : "A activer");
    lv_label_set_text(w_r0_k[4], "Capacites HMI");
    snprintf(caps_buf, sizeof caps_buf, "%d/9 (0x%03X)", caps_n, (unsigned)g_hmi_caps);
    lv_label_set_text(w_r0_v[4], caps_buf);
    lv_label_set_text(w_r0_k[5], "Eligibilite CarPlay / AA"); lv_label_set_text(w_r0_v[5], (g_sh.wide && (g_hmi_caps & CICFW_HOST_CAP_KEY)) ? "Compatible CIC High" : "A verifier");

    for (i = 0; i < 6; ++i) lv_obj_set_style_text_color(w_r0_v[i], cic_col(i == 3 || i == 5 ? CIC_TXT_OK : main_txt), 0);

    lv_label_set_text(w_r1_k[0], "Identifiant App");    lv_label_set_text(w_r1_v[0], cfw_app_id());
    lv_obj_set_style_text_color(w_r1_v[0], cic_col(main_txt), 0);
    lv_label_set_text(w_r1_k[1], "Bus Vehicule (CFW)");
    if (g_busy) { lv_label_set_text(w_r1_v[1], "Test en cours..."); lv_obj_set_style_text_color(w_r1_v[1], cic_col(CIC_TXT_WARN), 0); }
    else if (g_car_ok == 1) { lv_label_set_text(w_r1_v[1], "EN LIGNE (OK)"); lv_obj_set_style_text_color(w_r1_v[1], cic_col(CIC_TXT_OK), 0); }
    else if (g_car_ok == 0) { snprintf(buf, sizeof buf, "OFF (nrc=%u)", g_car_nrc); lv_label_set_text(w_r1_v[1], buf); lv_obj_set_style_text_color(w_r1_v[1], cic_col(CIC_TXT_ALERT), 0); }
    else { lv_label_set_text(w_r1_v[1], "Non teste"); lv_obj_set_style_text_color(w_r1_v[1], cic_col(CIC_COL_MUTED_DAY), 0); }

    lv_label_set_text(w_r1_k[2], "Stockage (DATA)");    lv_label_set_text(w_r1_v[2], g_data_ok == 1 ? "Lecture / Ecriture OK" : "En attente");
    lv_obj_set_style_text_color(w_r1_v[2], cic_col(g_data_ok == 1 ? CIC_TXT_OK : CIC_COL_MUTED_DAY), 0);
    lv_label_set_text(w_r1_k[3], "Cle USB (Export CSV)"); lv_label_set_text(w_r1_v[3], g_usb_ok == 1 ? "Detectee (RW)" : "Non detectee");
    lv_obj_set_style_text_color(w_r1_v[3], cic_col(g_usb_ok == 1 ? CIC_TXT_OK : CIC_TXT_WARN), 0);
    lv_label_set_text(w_r1_k[4], "Fonctionnement");
    snprintf(buf, sizeof buf, "%uh %02um %02us", (unsigned)(up_s / 3600u), (unsigned)((up_s / 60u) % 60u), (unsigned)(up_s % 60u));
    lv_label_set_text(w_r1_v[4], buf); lv_obj_set_style_text_color(w_r1_v[4], cic_col(main_txt), 0);
    lv_label_set_text(w_r1_k[5], "Securite Overlay");   lv_label_set_text(w_r1_v[5], "Processus isole");
    lv_obj_set_style_text_color(w_r1_v[5], cic_col(main_txt), 0);

    cic_shell_set_split_row(&g_sh, 0, "CFW Runtime", "v0.12.4", "API V1", 100, 0, 100, 0, g_theme_idx, g_night_mode);
    snprintf(buf, sizeof buf, "%d / 9", caps_n);
    cic_shell_set_split_row(&g_sh, 1, "Capacites HMI", buf, "Notice/Form/Page", caps_n, 0, 9, 0, g_theme_idx, g_night_mode);
    cic_shell_set_split_row(&g_sh, 2, "Bus Vehicule", g_car_ok == 1 ? "OK" : (g_car_ok == 0 ? "OFF" : "..."), g_car_note,
                            g_car_ok == 1 ? 100 : (g_car_ok == 0 ? 18 : 50), 0, 100, g_car_ok == 0 ? 2 : 0, g_theme_idx, g_night_mode);
    cic_shell_set_split_row(&g_sh, 3, "Stockage Data", g_data_ok == 1 ? "OK" : "...", g_usb_ok == 1 ? "USB OK" : "Interne",
                            g_data_ok == 1 ? 100 : 30, 0, 100, 0, g_theme_idx, g_night_mode);
    cic_shell_set_split_row(&g_sh, 4, "Pret CarPlay / AA", g_sh.wide ? "100 %" : "70 %", "CIC High detecte",
                            g_sh.wide ? 100 : 70, 0, 100, 0, g_theme_idx, g_night_mode);

    if (g_options_open) update_options();
}

static int cb_start(void) { cfw_log("cic-sysinfo 1.0.0 started"); publish_rows(); trigger_probe(); return 0; }
static void cb_stop(void) { cfw_log("cic-sysinfo stopped"); }

static int cb_open(CicFwUi *ui, int width, int height)
{
    static const char *const tb[4] = { "SYS", "BUS", "CHK", "OPT" };
    (void)ui;
    if (cic_shell_create(&g_sh, width, height, tb, "Systeme CIC", "Etat global") != 0) return -1;
    w_view0 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view0, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view0, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view0, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view0, 0, 0);
    lv_obj_set_style_pad_all(w_view0, 0, 0); lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_SCROLLABLE);
    build_list(w_view0, w_r0_row, w_r0_k, w_r0_v);

    w_view1 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view1, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view1, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view1, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view1, 0, 0);
    lv_obj_set_style_pad_all(w_view1, 0, 0); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_SCROLLABLE);
    build_list(w_view1, w_r1_row, w_r1_k, w_r1_v);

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
    else if (g_opt_idx == 2) { g_view = !g_view; g_tb_idx = g_view; apply_view(); }
    else if (g_opt_idx == 3) { trigger_probe(); update_options(); }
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
        else { g_sel_row = (g_sel_row + 1) % 6; update_ui(); }
        return 1;
    }
    if (k->key == CICFW_KEY_CCW || k->key == CICFW_KEY_UP) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 4) % 5; update_options(); }
        else { g_sel_row = (g_sel_row + 5) % 6; update_ui(); }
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
    else if (row == 1) { trigger_probe(); cfw_hmi_notice("Test Bus & Stockage lance", 2500, 0); }
}

static void cb_tick(uint32_t elapsed_ms) { g_ui_accum += elapsed_ms; if (g_visible && g_ui_accum >= 1000u) { g_ui_accum = 0; update_ui(); } }

static const CfwApp app = {
    .abi = CFW_APP_ABI, .struct_size = sizeof(CfwApp),
    .flags = CFW_APP_OWN_UI | CFW_APP_BACKGROUND, .contract = CICFW_UI_CONTRACT,
    .start = cb_start, .stop = cb_stop, .open = cb_open,
    .visible = cb_visible, .key = cb_key, .tick = cb_tick, .select = cb_select,
};
const CfwApp *cfw_app_query(void) { return &app; }
