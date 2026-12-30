/*
 * cic-fault-memory — Authentic BMW CIC Multi-ECU Fault Memory (R03)
 * Borderless hairline BMW list rows, direct medallion-to-row #E84210 connector,
 * default Multimedia (Champagne) theme matching CD/Multimedia menu.
 */
#include "cic_oem_ui.h"

#define ECU_COUNT 6
#define MAX_DTCS  8

typedef struct DtcDictEntry { unsigned code; const char *desc; } DtcDictEntry;
static const DtcDictEntry DTC_DICT[] = {
    { 0x480Au, "DPF colmate (contre-pression)" },
    { 0x481Au, "DPF fortement charge" },
    { 0x4507u, "Recirculation gaz EGR (debit)" },
    { 0x4501u, "Regulation EGR (ecart negatif)" },
    { 0x4212u, "Bougie prechauffage cyl. 1" },
    { 0x4222u, "Bougie prechauffage cyl. 2" },
    { 0x4232u, "Bougie prechauffage cyl. 3" },
    { 0x4242u, "Bougie prechauffage cyl. 4" },
    { 0x2AAFu, "Pompe carburant (plausibilite)" },
    { 0x29CFu, "Rates combustion cyl. 3" },
    { 0x30FFu, "Pression suralimentation basse" },
    { 0x4B90u, "Pression rail demarrage basse" },
    { 0x4F85u, "Rapport vitesse EGS (glissement)" },
    { 0x4E87u, "Electrovanne boite auto EGS" },
    { 0x5DF0u, "Pompe hydraulique DSC / ABS" },
    { 0x5DF1u, "Connecteur pompe DSC" },
    { 0x5E20u, "Capteur pression frein DSC" },
    { 0x5DC0u, "Capteur vitesse roue ARD" },
    { 0xA559u, "Coupure alimentation borne 30g" },
    { 0xA3ADu, "Signal CAN moteur absent" },
    { 0xA8C5u, "Feu de jour gauche en defaut" },
    { 0x9CB3u, "Capteur niveau assiette avant" },
    { 0xE18Fu, "Registre central CIC (reset)" },
    { 0xB7F8u, "Memoire configuration CIC" },
    { 0x931Du, "Batterie sous-tension (IBS)" },
};

static const char *lookup_dtc(unsigned code)
{
    unsigned i;
    for (i = 0; i < (unsigned)(sizeof(DTC_DICT) / sizeof(DTC_DICT[0])); ++i)
        if (DTC_DICT[i].code == code) return DTC_DICT[i].desc;
    return "Defaut specifique constructeur";
}

typedef struct DtcItem { unsigned code; int active; } DtcItem;
typedef struct EcuState {
    unsigned addr;
    const char *full_name;
    int online, dtc_count;
    DtcItem dtcs[MAX_DTCS];
} EcuState;

static EcuState g_ecus[ECU_COUNT] = {
    { 0x12u, "Moteur (0x12)",      0, 0, {{0,0}} },
    { 0x18u, "Boite auto (0x18)",  0, 0, {{0,0}} },
    { 0x29u, "ABS / DSC (0x29)",   0, 0, {{0,0}} },
    { 0x60u, "Combine (0x60)",     0, 0, {{0,0}} },
    { 0x63u, "Headunit (0x63)",    0, 0, {{0,0}} },
    { 0x00u, "Boitier JBBF (0x00)",0, 0, {{0,0}} },
};

static CicOemShell g_sh;
static int g_visible = 0, g_opened = 0;
static int g_view = 0, g_tb_idx = 0, g_sel_ecu = 0, g_sel_dtc = 0;
static int g_options_open = 0, g_opt_idx = 0, g_confirm_clear = 0;
static int g_theme_idx = CIC_DEFAULT_THEME, g_night_mode = 0;
static int g_sim_mode = 1, g_scanning = 0, g_scan_done = 0, g_cleared_once = 0;
static char g_status_msg[48] = "Scan pret";

static lv_obj_t *w_view0, *w_view1;
static lv_obj_t *w_ecu_row[ECU_COUNT], *w_ecu_addr[ECU_COUNT], *w_ecu_name[ECU_COUNT], *w_ecu_cnt[ECU_COUNT];
static lv_obj_t *w_dtc_hdr, *w_dtc_row[5], *w_dtc_code[5], *w_dtc_desc[5], *w_dtc_st[5];
static lv_obj_t *w_confirm_box, *w_confirm_lbl;

static EcuState g_job_ecus[ECU_COUNT];
static int g_job_action = 0;

static void seed_sim_faults(EcuState e[ECU_COUNT], int cleared)
{
    int i;
    for (i = 0; i < ECU_COUNT; ++i) { e[i].online = 1; e[i].dtc_count = 0; }
    if (cleared) return;
    e[0].dtc_count = 3;
    e[0].dtcs[0] = (DtcItem){ 0x480Au, 1 };
    e[0].dtcs[1] = (DtcItem){ 0x4507u, 0 };
    e[0].dtcs[2] = (DtcItem){ 0x4212u, 0 };
    e[2].dtc_count = 1; e[2].dtcs[0] = (DtcItem){ 0x5DF0u, 1 };
    e[3].dtc_count = 1; e[3].dtcs[0] = (DtcItem){ 0xA559u, 0 };
}

static void job_work(void *unused)
{
    int i;
    (void)unused;
    for (i = 0; i < ECU_COUNT; ++i) g_job_ecus[i] = g_ecus[i];
    if (g_sim_mode) { seed_sim_faults(g_job_ecus, g_job_action == 1 ? 1 : g_cleared_once); return; }
    for (i = 0; i < ECU_COUNT; ++i) {
        CfwCarStep step; CfwCarReply rep;
        if (g_job_action == 1) {
            static const uint8_t clr_cmd[3] = { 0x14u, 0xFFu, 0xFFu };
            step.bytes = clr_cmd; step.size = 3;
            if (cfw_car_query(g_job_ecus[i].addr, &step, 1, 0, 800, &rep) == 0) { g_job_ecus[i].online = 1; g_job_ecus[i].dtc_count = 0; }
        } else {
            static const uint8_t rd_cmd[4] = { 0x18u, 0x00u, 0xFFu, 0x00u };
            step.bytes = rd_cmd; step.size = 4; memset(&rep, 0, sizeof rep);
            if (cfw_car_query(g_job_ecus[i].addr, &step, 1, 0, 800, &rep) == 0 && rep.size >= 2) {
                int n = rep.bytes[1], j;
                g_job_ecus[i].online = 1; if (n > MAX_DTCS) n = MAX_DTCS; g_job_ecus[i].dtc_count = 0;
                for (j = 0; j < n && (uint32_t)(2 + j * 3 + 2) < rep.size; ++j) {
                    unsigned c = ((unsigned)rep.bytes[2 + j * 3] << 8) | rep.bytes[3 + j * 3];
                    g_job_ecus[i].dtcs[g_job_ecus[i].dtc_count++] = (DtcItem){ c, (rep.bytes[4 + j * 3] & 1u) != 0 };
                }
            } else { g_job_ecus[i].online = 0; g_job_ecus[i].dtc_count = 0; }
        }
    }
}

static void update_ui(void);
static void job_done(void *unused)
{
    int i;
    (void)unused; g_scanning = 0; g_scan_done = 1;
    cfw_lock();
    for (i = 0; i < ECU_COUNT; ++i) g_ecus[i] = g_job_ecus[i];
    if (g_job_action == 1) { if (g_sim_mode) g_cleared_once = 1; snprintf(g_status_msg, sizeof g_status_msg, "Memoire effacee"); }
    else snprintf(g_status_msg, sizeof g_status_msg, "Scan termine");
    cfw_unlock();
    if (g_visible) update_ui();
}

static void start_job(int action)
{
    if (g_scanning) return;
    g_job_action = action; g_scanning = 1;
    snprintf(g_status_msg, sizeof g_status_msg, action == 1 ? "Effacement..." : "Scan ECU...");
    if (cfw_job(job_work, job_done, 0) != 0) g_scanning = 0;
    if (g_visible) update_ui();
}

static void publish_rows(void)
{
    const char *rows[2];
    if (g_visible) return;
    rows[0] = "Ouvrir Fault Memory";
    rows[1] = g_sim_mode ? "Source: Simulation" : "Source: Vehicule";
    cfw_hmi_rows(rows, 2);
}

static void update_options(void)
{
    const char *names[5] = { "Theme CIC", "Eclairage", "Source", "Relancer scan", "Effacer tous DTC" };
    const char *vals[5];
    vals[0] = CIC_OEM_THEMES[g_theme_idx].name;
    vals[1] = g_night_mode ? "Nuit Ambre" : "Jour";
    vals[2] = g_sim_mode ? "Simulation" : "Vehicule";
    vals[3] = g_scanning ? "En cours" : "Scanner";
    vals[4] = "Contact mis";
    cic_shell_update_options(&g_sh, g_options_open, g_opt_idx, names, vals, g_theme_idx, g_night_mode);
}

static void apply_theme(void)
{
    if (!g_opened) return;
    cic_shell_apply_theme(&g_sh, g_theme_idx, g_night_mode);
    lv_obj_set_style_text_color(w_dtc_hdr, cic_col(g_night_mode ? CIC_COL_AMBER_NIGHT : CIC_OEM_THEMES[g_theme_idx].title), 0);
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_options();
    update_ui();
}

static void apply_view(void)
{
    if (!g_opened) return;
    if (g_view == 0) {
        lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Fault Memory");
    } else {
        g_sel_dtc = 0;
        lv_obj_add_flag(w_view0, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_sh.hdr_title, "Codes Defauts");
    }
    cic_shell_update_toolbar(&g_sh, g_tb_idx, g_view, g_options_open, g_theme_idx, g_night_mode);
    update_ui();
}

static void update_ui(void)
{
    int i, online_n = 0, total_dtc = 0;
    char buf[64];
    unsigned main_txt = g_night_mode ? CIC_COL_AMBER_NIGHT : CIC_COL_TEXT_DAY;
    if (!g_opened || !g_visible) return;
    cic_shell_update_clock(&g_sh);
    if (g_sh.split_src) lv_label_set_text(g_sh.split_src, g_sim_mode ? "SIM" : "ECU");

    for (i = 0; i < ECU_COUNT; ++i) {
        int f = (g_view == 0 && !g_options_open && i == g_sel_ecu);
        if (g_ecus[i].online) online_n++;
        total_dtc += g_ecus[i].dtc_count;
        cic_oem_style_row(w_ecu_row[i], f, g_theme_idx);
        snprintf(buf, sizeof buf, "0x%02X", g_ecus[i].addr);
        lv_label_set_text(w_ecu_addr[i], buf);
        lv_label_set_text(w_ecu_name[i], g_ecus[i].full_name);
        lv_obj_set_style_text_color(w_ecu_name[i], cic_col(f ? 0xFFFFFFu : main_txt), 0);
        if (!g_ecus[i].online) {
            lv_label_set_text(w_ecu_cnt[i], g_scan_done ? "Hors ligne" : "...");
            lv_obj_set_style_text_color(w_ecu_cnt[i], cic_col(CIC_COL_DIM_DAY), 0);
        } else if (g_ecus[i].dtc_count == 0) {
            lv_label_set_text(w_ecu_cnt[i], "OK");
            lv_obj_set_style_text_color(w_ecu_cnt[i], cic_col(CIC_TXT_OK), 0);
        } else {
            snprintf(buf, sizeof buf, "%d defaut%s", g_ecus[i].dtc_count, g_ecus[i].dtc_count > 1 ? "s" : "");
            lv_label_set_text(w_ecu_cnt[i], buf);
            lv_obj_set_style_text_color(w_ecu_cnt[i], cic_col(CIC_TXT_ALERT), 0);
        }
    }

    {
        EcuState *e = &g_ecus[g_sel_ecu];
        snprintf(buf, sizeof buf, "%s - %d code(s)", e->full_name, e->dtc_count);
        lv_label_set_text(w_dtc_hdr, buf);
        for (i = 0; i < 5; ++i) {
            int f = (g_view == 1 && !g_options_open && i == g_sel_dtc);
            if (i < e->dtc_count) {
                lv_obj_clear_flag(w_dtc_row[i], LV_OBJ_FLAG_HIDDEN);
                cic_oem_style_row(w_dtc_row[i], f, g_theme_idx);
                snprintf(buf, sizeof buf, "%04X", e->dtcs[i].code);
                lv_label_set_text(w_dtc_code[i], buf);
                lv_label_set_text(w_dtc_desc[i], lookup_dtc(e->dtcs[i].code));
                lv_label_set_text(w_dtc_st[i], e->dtcs[i].active ? "ACTIF" : "MEM.");
                lv_obj_set_style_text_color(w_dtc_st[i], cic_col(e->dtcs[i].active ? CIC_TXT_ALERT : CIC_TXT_WARN), 0);
            } else if (i == 0 && e->dtc_count == 0) {
                lv_obj_clear_flag(w_dtc_row[0], LV_OBJ_FLAG_HIDDEN);
                cic_oem_style_row(w_dtc_row[0], f, g_theme_idx);
                lv_label_set_text(w_dtc_code[0], "OK");
                lv_label_set_text(w_dtc_desc[0], e->online ? "Aucun defaut enregistre" : "Calculateur non joignable");
                lv_label_set_text(w_dtc_st[0], "");
            } else lv_obj_add_flag(w_dtc_row[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    /* Direct medallion-to-row #E84210 connector */
    if (!g_options_open && !g_confirm_clear) {
        int ry = (g_view == 0) ? (g_sh.zone_y + 12 + g_sel_ecu * 67 + 31) : (g_sh.zone_y + 52 + g_sel_dtc * 70 + 32);
        cic_shell_point_connector(&g_sh, g_sh.zone_x + 8, ry, 1);
    }

    if (g_confirm_clear) lv_obj_clear_flag(w_confirm_box, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(w_confirm_box, LV_OBJ_FLAG_HIDDEN);

    snprintf(buf, sizeof buf, "%d / %d", online_n, ECU_COUNT);
    cic_shell_set_split_row(&g_sh, 0, "ECU repondants", buf, "", online_n, 0, ECU_COUNT, online_n == 0 ? 2 : 0, g_theme_idx, g_night_mode);
    snprintf(buf, sizeof buf, "%d DTC", total_dtc);
    cic_shell_set_split_row(&g_sh, 1, "Total defauts", buf, total_dtc == 0 ? "Memoire vierge" : "A controler",
                            total_dtc, 0, 10, total_dtc == 0 ? 0 : 2, g_theme_idx, g_night_mode);
    snprintf(buf, sizeof buf, "%d def.", g_ecus[0].dtc_count);
    cic_shell_set_split_row(&g_sh, 2, "Moteur (0x12)", g_ecus[0].online ? buf : "OFF", "",
                            g_ecus[0].dtc_count, 0, 5, g_ecus[0].dtc_count == 0 ? 0 : 2, g_theme_idx, g_night_mode);
    snprintf(buf, sizeof buf, "%d def.", g_ecus[2].dtc_count);
    cic_shell_set_split_row(&g_sh, 3, "Securite (DSC)", g_ecus[2].online ? buf : "OFF", "",
                            g_ecus[2].dtc_count, 0, 5, g_ecus[2].dtc_count == 0 ? 0 : 4, g_theme_idx, g_night_mode);
    cic_shell_set_split_row(&g_sh, 4, "Etat scan", g_status_msg, g_sim_mode ? "Mode IDEmu" : "Bus KWP/UDS",
                            g_scanning ? 55 : 100, 0, 100, g_scanning ? 4 : 0, g_theme_idx, g_night_mode);

    if (g_options_open) update_options();
}

static int cb_start(void) { seed_sim_faults(g_ecus, 0); g_scan_done = 1; cfw_log("cic-fault-memory 1.0.0 started"); publish_rows(); return 0; }
static void cb_stop(void) { cfw_log("cic-fault-memory stopped"); }

static int cb_open(CicFwUi *ui, int width, int height)
{
    static const char *const tb[4] = { "ECU", "DTC", "SCN", "CLR" };
    int i, w;
    (void)ui;
    if (cic_shell_create(&g_sh, width, height, tb, "Fault Memory", "Synthese ECU") != 0) return -1;
    w = g_sh.zone_w - 16;

    w_view0 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view0, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view0, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view0, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view0, 0, 0);
    lv_obj_set_style_pad_all(w_view0, 0, 0); lv_obj_clear_flag(w_view0, LV_OBJ_FLAG_SCROLLABLE);
    for (i = 0; i < ECU_COUNT; ++i) {
        w_ecu_row[i] = lv_obj_create(w_view0);
        lv_obj_set_pos(w_ecu_row[i], 8, 12 + i * 67); lv_obj_set_size(w_ecu_row[i], w, 62);
        w_ecu_addr[i] = cic_mk_label(w_ecu_row[i], "", &lv_font_montserrat_14, CIC_COL_MUTED_DAY);
        lv_obj_align(w_ecu_addr[i], LV_ALIGN_LEFT_MID, 14, 0);
        w_ecu_name[i] = cic_mk_label(w_ecu_row[i], "", &lv_font_montserrat_20, CIC_COL_TEXT_DAY);
        lv_obj_align(w_ecu_name[i], LV_ALIGN_LEFT_MID, 76, 0);
        w_ecu_cnt[i] = cic_mk_label(w_ecu_row[i], "", &lv_font_montserrat_20, CIC_TXT_OK);
        lv_obj_align(w_ecu_cnt[i], LV_ALIGN_RIGHT_MID, -14, 0);
    }

    w_view1 = lv_obj_create(g_sh.scr);
    lv_obj_set_pos(w_view1, g_sh.zone_x, g_sh.zone_y); lv_obj_set_size(w_view1, g_sh.zone_w, g_sh.zone_h);
    lv_obj_set_style_bg_opa(w_view1, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(w_view1, 0, 0);
    lv_obj_set_style_pad_all(w_view1, 0, 0); lv_obj_clear_flag(w_view1, LV_OBJ_FLAG_SCROLLABLE);
    w_dtc_hdr = cic_mk_label(w_view1, "", &lv_font_montserrat_20, CIC_OEM_THEMES[g_theme_idx].title);
    lv_obj_set_pos(w_dtc_hdr, 12, 14);
    for (i = 0; i < 5; ++i) {
        w_dtc_row[i] = lv_obj_create(w_view1);
        lv_obj_set_pos(w_dtc_row[i], 8, 52 + i * 70); lv_obj_set_size(w_dtc_row[i], w, 64);
        w_dtc_code[i] = cic_mk_label(w_dtc_row[i], "", &lv_font_montserrat_20, CIC_OEM_THEMES[g_theme_idx].title);
        lv_obj_align(w_dtc_code[i], LV_ALIGN_LEFT_MID, 14, 0);
        w_dtc_desc[i] = cic_mk_label(w_dtc_row[i], "", &lv_font_montserrat_14, CIC_COL_TEXT_DAY);
        lv_obj_align(w_dtc_desc[i], LV_ALIGN_LEFT_MID, 96, 0);
        w_dtc_st[i] = cic_mk_label(w_dtc_row[i], "", &lv_font_montserrat_14, CIC_TXT_ALERT);
        lv_obj_align(w_dtc_st[i], LV_ALIGN_RIGHT_MID, -14, 0);
    }

    w_confirm_box = lv_obj_create(g_sh.scr);
    lv_obj_set_size(w_confirm_box, 540, 124);
    lv_obj_align(w_confirm_box, LV_ALIGN_CENTER, -120, 0);
    cic_style_flat(w_confirm_box, 0x20130Eu, 0x0A0706u, 2, CIC_COL_ORANGE, 2);
    w_confirm_lbl = cic_mk_label(w_confirm_box,
        "Effacer tous les defauts ?\nContact mis, moteur coupe.\nPUSH = Confirmer   |   BACK = Annuler",
        &lv_font_montserrat_20, 0xFFFFFFu);
    lv_obj_set_style_text_align(w_confirm_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(w_confirm_lbl);
    lv_obj_add_flag(w_confirm_box, LV_OBJ_FLAG_HIDDEN);

    cic_shell_finalize_zorder(&g_sh, 0);
    g_opened = 1; g_visible = 1;
    apply_theme(); apply_view();
    return 0;
}

static void cb_visible(int on) { g_visible = on != 0; if (g_visible) update_ui(); else { g_options_open = 0; g_confirm_clear = 0; publish_rows(); } }

static void activate_option(void)
{
    if (g_opt_idx == 0) { g_theme_idx = (g_theme_idx + 1) % CIC_OEM_THEME_COUNT; apply_theme(); }
    else if (g_opt_idx == 1) { g_night_mode = !g_night_mode; apply_theme(); }
    else if (g_opt_idx == 2) { g_sim_mode = !g_sim_mode; g_cleared_once = 0; start_job(0); update_options(); }
    else if (g_opt_idx == 3) start_job(0);
    else if (g_opt_idx == 4) { g_options_open = 0; g_confirm_clear = 1; update_options(); update_ui(); }
}

static int cb_key(const CicFwKeyEventV1 *k)
{
    if (!k || !k->pressed) return 0;
    if (g_confirm_clear) {
        if (k->key == CICFW_KEY_PUSH) { g_confirm_clear = 0; start_job(1); return 1; }
        if (k->key == CICFW_KEY_BACK || k->key == CICFW_KEY_LEFT) { g_confirm_clear = 0; update_ui(); return 1; }
        return 1;
    }
    if (k->key == CICFW_KEY_BACK) {
        if (g_options_open) { g_options_open = 0; update_options(); update_ui(); return 1; }
        if (g_view == 1) { g_view = 0; g_tb_idx = 0; apply_view(); return 1; }
        cfw_hmi_fullscreen(0); return 1;
    }
    if (k->key == CICFW_KEY_CW || k->key == CICFW_KEY_DOWN) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 1) % 5; update_options(); }
        else if (g_view == 0) { g_sel_ecu = (g_sel_ecu + 1) % ECU_COUNT; update_ui(); }
        else { int mx = g_ecus[g_sel_ecu].dtc_count > 0 ? g_ecus[g_sel_ecu].dtc_count : 1; if (mx > 5) mx = 5; g_sel_dtc++; if (g_sel_dtc >= mx) g_sel_dtc = 0; update_ui(); }
        return 1;
    }
    if (k->key == CICFW_KEY_CCW || k->key == CICFW_KEY_UP) {
        if (g_options_open) { g_opt_idx = (g_opt_idx + 4) % 5; update_options(); }
        else if (g_view == 0) { g_sel_ecu = (g_sel_ecu + ECU_COUNT - 1) % ECU_COUNT; update_ui(); }
        else { int mx = g_ecus[g_sel_ecu].dtc_count > 0 ? g_ecus[g_sel_ecu].dtc_count : 1; if (mx > 5) mx = 5; g_sel_dtc--; if (g_sel_dtc < 0) g_sel_dtc = mx - 1; update_ui(); }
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
        else if (g_view == 0) { g_view = 1; g_tb_idx = 1; apply_view(); }
        else { g_view = 0; g_tb_idx = 0; apply_view(); }
        return 1;
    }
    return 0;
}

static void cb_select(int row)
{
    if (row == 0) cfw_hmi_fullscreen(1);
    else if (row == 1) { g_sim_mode = !g_sim_mode; publish_rows(); start_job(0); }
}
static void cb_tick(uint32_t elapsed_ms) { (void)elapsed_ms; }

static const CfwApp app = {
    .abi = CFW_APP_ABI, .struct_size = sizeof(CfwApp),
    .flags = CFW_APP_OWN_UI | CFW_APP_BACKGROUND, .contract = CICFW_UI_CONTRACT,
    .start = cb_start, .stop = cb_stop, .open = cb_open,
    .visible = cb_visible, .key = cb_key, .tick = cb_tick, .select = cb_select,
};
const CfwApp *cfw_app_query(void) { return &app; }
