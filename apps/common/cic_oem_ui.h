/*
 * cic_oem_ui.h — Authentic BMW CIC OEM Multi-Theme Shell for CFW v0.12.4 Apps (LVGL 8.3).
 *
 * Matches real BMW CIC Headunit visuals (CD/Multimedia, Tonalite, Menu principal):
 *   - Default theme matches parent menu: CIC_DEFAULT_THEME = 1 (Multimedia Champagne/Bronze)
 *   - 50 px vertical metallic header with 1 px top specular highlight + recessed HH:MM clock box
 *   - 5 subtle concentric Bezier rings behind the left panel
 *   - 3-layer sculpted metallic bevel arcs (shadow + mid + specular) left & split-screen
 *   - 88x88 px glossy BMW medallion centered on the left arc with crisp white <  > arrows
 *   - Direct #E84210 diagonal elbow connector + 7x7 chrome-rim anchor dot
 *   - Borderless hairline list row helper (cic_oem_style_row)
 *   - Subtle curved scrollbar groove + silver thumb on right inner edge of main pane
 *   - Restrained authentic BMW color hierarchy (white / warm grey / theme / #E84210)
 *   - 8 CIC themes + Day / BMW Night Amber in slide-over Options drawer
 */
#ifndef CIC_OEM_UI_H
#define CIC_OEM_UI_H

#include <cicfw/app.h>
#include <stdio.h>
#include <string.h>

/* ---- Default Theme Matches Parent Menu (CD/Multimedia = 1) ---- */
#ifndef CIC_DEFAULT_THEME
#define CIC_DEFAULT_THEME 1
#endif

/* ---- Authentic BMW CIC Restrained Palette ---- */
#define CIC_COL_ORANGE       0xE84210u
#define CIC_COL_ORANGE_GLOW  0xF25420u
#define CIC_COL_AMBER_NIGHT  0xFF8A3Du
#define CIC_COL_AMBER_DIM    0xC26E38u
#define CIC_COL_AMBER_TICK   0xFF7B2Eu
#define CIC_COL_BLUE         0x5A96C8u
#define CIC_COL_BLUE_HI      0x8EC0EAu
#define CIC_COL_BLUE_LO      0x214B72u
#define CIC_COL_GREEN        0x6D9C7Au /* Restrained OEM sage (never neon lime) */
#define CIC_COL_GREEN_HI     0xA8C8AEu
#define CIC_COL_GREEN_LO     0x2C4A34u
#define CIC_COL_RED          0xD83820u
#define CIC_COL_RED_HI       0xF25A38u
#define CIC_COL_RED_LO       0x6E180Au
#define CIC_COL_WARN_AMBER   0xD98422u
#define CIC_COL_HAIRLINE     0x2E2C28u
#define CIC_COL_TEXT_DAY     0xF4F3F0u
#define CIC_COL_MUTED_DAY    0x959188u
#define CIC_COL_DIM_DAY      0x68655Eu

/* Semantic value tones (restrained OEM) */
#define CIC_TXT_OK           0xD6E4D8u
#define CIC_TXT_WARN         0xE29434u
#define CIC_TXT_ALERT        0xF05428u

typedef struct CicOemTheme {
    const char *name;
    unsigned hdr_top, hdr_bot, hdr_line;
    unsigned split_top, split_bot, split_line;
    unsigned title, title_dim;
    unsigned arc_hi, arc_mid;
    unsigned bg_top, bg_bot, left_fill;
    unsigned bar_hi, bar_mid, bar_lo;
    unsigned dial_accent, needle;
    unsigned ring_col;
} CicOemTheme;

#define CIC_OEM_THEME_COUNT 8
static const CicOemTheme CIC_OEM_THEMES[CIC_OEM_THEME_COUNT] = {
    { /* 0: Info vehicule — Titanium Blue-Grey */
        "Info vehicule",
        0x2D3B49u, 0x10161Cu, 0x7C9BB8u,
        0x1C252Eu, 0x090C10u, 0x4C6175u,
        0xC5D6E6u, 0x8BA1B6u,
        0xC2D6E8u, 0x637C94u,
        0x141619u, 0x0B0C0Eu, 0x0B0F13u,
        0xD4E2F0u, 0x7F9BB6u, 0x3C5063u,
        0x8CA8C4u, 0xE84210u,
        0x2A3642u
    },
    { /* 1: Multimedia — Authentic BMW Champagne Gold / Bronze (CD/Multimedia) */
        "Multimedia",
        0x4A3C26u, 0x16120Cu, 0x9C8556u,
        0x2B2317u, 0x0D0B08u, 0x6B5B3Du,
        0xD8C496u, 0xA69369u,
        0xE6D2A2u, 0x9A8152u,
        0x141312u, 0x0C0B0Au, 0x120E09u,
        0xE6D8B8u, 0xAD9669u, 0x52442Au,
        0xC9B282u, 0xE84210u,
        0x3B3020u
    },
    { /* 2: Reglages — Brushed Steel / Silver */
        "Reglages",
        0x3A3D42u, 0x141619u, 0x888E96u,
        0x222428u, 0x0B0C0Eu, 0x585E66u,
        0xD8DCE2u, 0x9EA4ACu,
        0xE0E4EAu, 0x7A8088u,
        0x141517u, 0x0C0D0Eu, 0x0F1012u,
        0xE4E7ECu, 0x9AA0A8u, 0x4A4F56u,
        0xA6ACB4u, 0xE84210u,
        0x303338u
    },
    { /* 3: Radio — Warm Copper / Amber */
        "Radio",
        0x4A2C19u, 0x180E08u, 0xAD7244u,
        0x2A1910u, 0x0C0805u, 0x724729u,
        0xE6AE80u, 0xB3815Bu,
        0xEEB688u, 0x9E6235u,
        0x151210u, 0x0C0A09u, 0x130B07u,
        0xEFC098u, 0xB87444u, 0x5A351Au,
        0xCF8A56u, 0xE84210u,
        0x3D2618u
    },
    { /* 4: Navigation — Emerald / Sage */
        "Navigation",
        0x213E30u, 0x0B1611u, 0x629A7Eu,
        0x14261Eu, 0x080D0Bu, 0x3F6A55u,
        0xA6D4BCu, 0x76A38Bu,
        0xA2D6BCu, 0x52866Cu,
        0x111513u, 0x0A0D0Bu, 0x0A110Du,
        0xBBE0CEu, 0x66A384u, 0x2E5240u,
        0x7AB898u, 0xE84210u,
        0x1F362Au
    },
    { /* 5: Telephone — Sapphire Blue */
        "Telephone",
        0x1F3350u, 0x0A1220u, 0x5F88BCu,
        0x142033u, 0x070B12u, 0x3E5F88u,
        0xA4C6EEu, 0x7698C0u,
        0x9EC4F0u, 0x4E76AAu,
        0x101319u, 0x0A0C10u, 0x080E16u,
        0xB6D2F5u, 0x5A8AC4u, 0x2B486Du,
        0x6D9ED8u, 0xE84210u,
        0x1E2E46u
    },
    { /* 6: Sport Rouge — Crimson / Carbon */
        "Sport Rouge",
        0x501717u, 0x180707u, 0xC9382Cu,
        0x2A0F0Fu, 0x0B0404u, 0x7E241Du,
        0xFF8276u, 0xC9685Fu,
        0xFF6B5Du, 0xA8261Cu,
        0x160F0Fu, 0x0B0707u, 0x130707u,
        0xFF8274u, 0xD13224u, 0x5E130Cu,
        0xE53B2Cu, 0xF2F2F2u,
        0x3D1818u
    },
    { /* 7: Sport Bleu — BMW M Estoril Blue */
        "Sport Bleu",
        0x143D68u, 0x071426u, 0x3F9EFFu,
        0x0E243Eu, 0x050C15u, 0x255E9Cu,
        0x82C4FFu, 0x5595D0u,
        0x7AC0FFu, 0x2A74C4u,
        0x0E1319u, 0x090C10u, 0x070E18u,
        0x8CC9FFu, 0x2F85E0u, 0x123B68u,
        0x2E93FFu, 0xE84210u,
        0x16304Cu
    },
};

static inline lv_color_t cic_col(unsigned hex) { return lv_color_hex(hex); }

static inline int cic_clamp(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline void cic_style_flat(lv_obj_t *o, unsigned bg_top, unsigned bg_bot,
                                  int bw, unsigned border, int rad)
{
    lv_obj_set_style_bg_color(o, cic_col(bg_top), 0);
    lv_obj_set_style_bg_grad_color(o, cic_col(bg_bot), 0);
    lv_obj_set_style_bg_grad_dir(o, bg_top == bg_bot ? LV_GRAD_DIR_NONE : LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_border_color(o, cic_col(border), 0);
    lv_obj_set_style_border_side(o, LV_BORDER_SIDE_FULL, 0);
    lv_obj_set_style_radius(o, rad, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}

/* Authentic borderless BMW CIC list row:
 * Unfocused = transparent with ONLY a 1 px bottom hairline.
 * Focused   = #E84210 2 px rectangle + dark glossy fill. */
static inline void cic_oem_style_row(lv_obj_t *o, int focused, int theme_idx)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[theme_idx % CIC_OEM_THEME_COUNT];
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    if (focused) {
        cic_style_flat(o, 0x221610u, 0x0A0807u, 2, CIC_COL_ORANGE, 2);
    } else {
        lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(o, 1, 0);
        lv_obj_set_style_border_color(o, cic_col(th->split_line), 0);
        lv_obj_set_style_border_side(o, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_radius(o, 0, 0);
    }
}

static inline lv_obj_t *cic_mk_label(lv_obj_t *parent, const char *txt,
                                     const lv_font_t *font, unsigned hex)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, cic_col(hex), 0);
    return l;
}

static inline void cic_set_bar_tone(lv_obj_t *bar, int tone, int theme_idx)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[theme_idx % CIC_OEM_THEME_COUNT];
    unsigned hi = th->bar_hi, lo = th->bar_lo;
    /* Restrained authentic BMW bar palette */
    if (tone == 1)      { hi = CIC_COL_BLUE_HI;   lo = CIC_COL_BLUE_LO; }
    else if (tone == 2) { hi = CIC_COL_RED_HI;    lo = CIC_COL_RED_LO; }
    else if (tone == 3) { hi = CIC_COL_GREEN_HI;  lo = CIC_COL_GREEN_LO; }
    else if (tone == 4) { hi = 0xEFA044u;         lo = 0x7A4610u; }
    else if (tone == 5) { hi = 0xF4F4F4u;         lo = 0x6A6A6Au; } /* pure silver */
    lv_obj_set_style_bg_color(bar, cic_col(hi), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(bar, cic_col(lo), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(bar, LV_GRAD_DIR_VER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 0, LV_PART_INDICATOR);
}

static inline void cic_build_bezier_arc(lv_point_t out[9], int x_end, int x_mid, int y0, int y1)
{
    int i;
    for (i = 0; i < 9; ++i) {
        double t = (double)i / 8.0;
        double omt = 1.0 - t;
        double x = omt * omt * x_end + 2.0 * omt * t * x_mid + t * t * x_end;
        double y = (double)y0 + ((double)(y1 - y0)) * t;
        out[i].x = (lv_coord_t)(x + 0.5);
        out[i].y = (lv_coord_t)(y + 0.5);
    }
}

typedef struct CicOemShell {
    int w, h, wide;
    int zone_x, zone_y, zone_w, zone_h;
    int med_cx, med_cy, med_r;
    uint32_t clock_last_min;
    lv_obj_t *scr, *left_bg, *hdr_main, *hdr_split, *hdr_line_top, *hdr_line_bot;
    lv_obj_t *hdr_bars[3], *hdr_title, *hdr_sub;
    lv_obj_t *split_title, *split_src, *clock_box, *clock_lbl;
    lv_obj_t *left_rings[5];
    lv_point_t left_ring_pts[5][9];
    lv_obj_t *arc_left_sh, *arc_left_mid, *arc_left_hi;
    lv_obj_t *arc_split_sh, *arc_split_mid, *arc_split_hi;
    lv_point_t left_arc_pts[9];
    lv_point_t split_arc_pts[9];
    lv_obj_t *scroll_track, *scroll_thumb;
    lv_point_t scroll_pts[9], thumb_pts[3];
    lv_obj_t *right_tab, *split_badge, *split_badge_lbl;
    lv_obj_t *medallion, *med_arrows;
    lv_obj_t *conn_line, *conn_dot;
    lv_point_t conn_pts[3];
    lv_obj_t *tb_btns[4], *tb_lbls[4];
    lv_obj_t *split;
    lv_obj_t *sp_div[4], *sp_name[5], *sp_val[5], *sp_peak[5], *sp_bar[5];
    lv_obj_t *opt_drawer, *opt_hdr, *opt_hdr_lbl;
    lv_obj_t *opt_row[5], *opt_name[5], *opt_val[5];
} CicOemShell;

static inline int cic_shell_create(CicOemShell *s, int width, int height,
                                   const char *const tb_txt[4],
                                   const char *init_title,
                                   const char *init_split_title)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[CIC_DEFAULT_THEME];
    int i, main_w, tb_x, tb_w, hdr_h = 50;
    memset(s, 0, sizeof *s);
    s->w = width;
    s->h = height;
    s->wide = (width >= 1000);
    s->clock_last_min = 99999u;
    s->zone_x = s->wide ? 160 : 128;
    s->zone_y = hdr_h;
    s->zone_w = s->wide ? 634 : (width - s->zone_x - 14);
    s->zone_h = height - hdr_h;
    s->med_r  = s->wide ? 44 : 38;
    s->med_cx = s->wide ? 64 : 52;
    s->med_cy = s->wide ? 248 : 250;

    s->scr = lv_scr_act();
    if (!s->scr) return -1;
    cic_style_flat(s->scr, th->bg_top, th->bg_bot, 0, th->bg_bot, 0);
    lv_obj_set_size(s->scr, width, height);

    /* Left background behind concentric rings & arc */
    s->left_bg = lv_obj_create(s->scr);
    lv_obj_set_pos(s->left_bg, 0, 0);
    lv_obj_set_size(s->left_bg, s->wide ? 86 : 66, height);
    cic_style_flat(s->left_bg, th->left_fill, th->bg_bot, 0, th->bg_bot, 0);

    /* 5 subtle concentric BMW rings on far-left panel */
    for (i = 0; i < 5; ++i) {
        int xr = (s->wide ? 18 : 10) + i * 13;
        cic_build_bezier_arc(s->left_ring_pts[i], xr, xr - 20, 40, height + 20);
        s->left_rings[i] = lv_line_create(s->scr);
        lv_line_set_points(s->left_rings[i], s->left_ring_pts[i], 9);
        lv_obj_set_style_line_width(s->left_rings[i], 1, 0);
        lv_obj_set_style_line_color(s->left_rings[i], cic_col(th->ring_col), 0);
        lv_obj_set_style_line_opa(s->left_rings[i], LV_OPA_70, 0);
    }

    /* Sculpted 3-layer metallic left arc */
    cic_build_bezier_arc(s->left_arc_pts, s->wide ? 90 : 68, s->wide ? 62 : 44, 0, height);
    s->arc_left_sh = lv_line_create(s->scr);
    lv_line_set_points(s->arc_left_sh, s->left_arc_pts, 9);
    lv_obj_set_style_line_width(s->arc_left_sh, 7, 0);
    lv_obj_set_style_line_color(s->arc_left_sh, cic_col(0x050504u), 0);

    s->arc_left_mid = lv_line_create(s->scr);
    lv_line_set_points(s->arc_left_mid, s->left_arc_pts, 9);
    lv_obj_set_style_line_width(s->arc_left_mid, 4, 0);
    lv_obj_set_style_line_color(s->arc_left_mid, cic_col(th->arc_mid), 0);

    s->arc_left_hi = lv_line_create(s->scr);
    lv_line_set_points(s->arc_left_hi, s->left_arc_pts, 9);
    lv_obj_set_style_line_width(s->arc_left_hi, 2, 0);
    lv_obj_set_style_line_color(s->arc_left_hi, cic_col(th->arc_hi), 0);

    /* Authentic 50 px Metallic Header */
    main_w = s->wide ? 850 : width;
    s->hdr_main = lv_obj_create(s->scr);
    lv_obj_set_pos(s->hdr_main, 0, 0);
    lv_obj_set_size(s->hdr_main, main_w, hdr_h);
    cic_style_flat(s->hdr_main, th->hdr_top, th->hdr_bot, 0, th->hdr_line, 0);

    s->hdr_line_top = lv_obj_create(s->scr);
    lv_obj_set_pos(s->hdr_line_top, 0, 0);
    lv_obj_set_size(s->hdr_line_top, width, 1);
    cic_style_flat(s->hdr_line_top, th->arc_hi, th->arc_hi, 0, th->arc_hi, 0);
    lv_obj_set_style_bg_opa(s->hdr_line_top, LV_OPA_50, 0);

    s->hdr_line_bot = lv_obj_create(s->scr);
    lv_obj_set_pos(s->hdr_line_bot, 0, hdr_h - 1);
    lv_obj_set_size(s->hdr_line_bot, width, 1);
    cic_style_flat(s->hdr_line_bot, th->hdr_line, th->hdr_line, 0, th->hdr_line, 0);

    /* Authentic BMW CIC ≡ sub-menu icon */
    for (i = 0; i < 3; ++i) {
        s->hdr_bars[i] = lv_obj_create(s->hdr_main);
        lv_obj_set_pos(s->hdr_bars[i], s->wide ? 102 : 82, 18 + i * 6);
        lv_obj_set_size(s->hdr_bars[i], 15, 2);
        cic_style_flat(s->hdr_bars[i], th->title, th->title, 0, th->title, 0);
    }

    s->hdr_title = cic_mk_label(s->hdr_main, init_title, &lv_font_montserrat_20, th->title);
    lv_obj_set_pos(s->hdr_title, s->wide ? 126 : 106, 14);

    s->hdr_sub = cic_mk_label(s->hdr_main, th->name, &lv_font_montserrat_14, th->title_dim);
    if (s->wide) lv_obj_align(s->hdr_sub, LV_ALIGN_RIGHT_MID, -26, 0);
    else lv_obj_add_flag(s->hdr_sub, LV_OBJ_FLAG_HIDDEN);

    if (s->wide) {
        /* Split-screen header */
        s->hdr_split = lv_obj_create(s->scr);
        lv_obj_set_pos(s->hdr_split, 850, 0);
        lv_obj_set_size(s->hdr_split, width - 850, hdr_h);
        cic_style_flat(s->hdr_split, th->split_top, th->split_bot, 0, th->split_line, 0);

        s->split_title = cic_mk_label(s->hdr_split, init_split_title, &lv_font_montserrat_20, th->title_dim);
        lv_obj_set_pos(s->split_title, 22, 14);

        s->split_src = cic_mk_label(s->hdr_split, "SIM", &lv_font_montserrat_14, CIC_COL_MUTED_DAY);
        lv_obj_align(s->split_src, LV_ALIGN_RIGHT_MID, -142, 0);

        s->clock_box = lv_obj_create(s->hdr_split);
        lv_obj_set_size(s->clock_box, 112, 26);
        lv_obj_align(s->clock_box, LV_ALIGN_RIGHT_MID, -20, 0);
        cic_style_flat(s->clock_box, 0x050504u, 0x11100Eu, 1, 0x3C3830u, 2);
        s->clock_lbl = cic_mk_label(s->clock_box, "--:--", &lv_font_montserrat_14, 0xD9D6CEu);
        lv_obj_center(s->clock_lbl);

        /* Subtle curved scrollbar groove inside right edge of main pane */
        cic_build_bezier_arc(s->scroll_pts, 804, 796, hdr_h + 18, height - 18);
        s->scroll_track = lv_line_create(s->scr);
        lv_line_set_points(s->scroll_track, s->scroll_pts, 9);
        lv_obj_set_style_line_width(s->scroll_track, 4, 0);
        lv_obj_set_style_line_color(s->scroll_track, cic_col(0x282622u), 0);
        lv_obj_set_style_line_rounded(s->scroll_track, 1, 0);

        s->thumb_pts[0] = s->scroll_pts[1];
        s->thumb_pts[1] = s->scroll_pts[2];
        s->thumb_pts[2] = s->scroll_pts[3];
        s->scroll_thumb = lv_line_create(s->scr);
        lv_line_set_points(s->scroll_thumb, s->thumb_pts, 3);
        lv_obj_set_style_line_width(s->scroll_thumb, 4, 0);
        lv_obj_set_style_line_color(s->scroll_thumb, cic_col(th->arc_mid), 0);
        lv_obj_set_style_line_rounded(s->scroll_thumb, 1, 0);

        /* Sculpted 3-layer metallic split-screen divider arc */
        cic_build_bezier_arc(s->split_arc_pts, 852, 824, hdr_h, height);
        s->arc_split_sh = lv_line_create(s->scr);
        lv_line_set_points(s->arc_split_sh, s->split_arc_pts, 9);
        lv_obj_set_style_line_width(s->arc_split_sh, 7, 0);
        lv_obj_set_style_line_color(s->arc_split_sh, cic_col(0x050504u), 0);

        s->arc_split_mid = lv_line_create(s->scr);
        lv_line_set_points(s->arc_split_mid, s->split_arc_pts, 9);
        lv_obj_set_style_line_width(s->arc_split_mid, 4, 0);
        lv_obj_set_style_line_color(s->arc_split_mid, cic_col(th->arc_mid), 0);

        s->arc_split_hi = lv_line_create(s->scr);
        lv_line_set_points(s->arc_split_hi, s->split_arc_pts, 9);
        lv_obj_set_style_line_width(s->arc_split_hi, 2, 0);
        lv_obj_set_style_line_color(s->arc_split_hi, cic_col(th->arc_hi), 0);

        /* Center split badge */
        s->split_badge = lv_obj_create(s->scr);
        lv_obj_set_pos(s->split_badge, 814, 230);
        lv_obj_set_size(s->split_badge, 38, 38);
        cic_style_flat(s->split_badge, 0x1A1815u, 0x080706u, 1, th->arc_hi, LV_RADIUS_CIRCLE);
        s->split_badge_lbl = cic_mk_label(s->split_badge, "i", &lv_font_montserrat_14, th->title_dim);
        lv_obj_center(s->split_badge_lbl);

        /* Far-right '+' split tab */
        s->right_tab = lv_obj_create(s->scr);
        lv_obj_set_pos(s->right_tab, width - 22, 224);
        lv_obj_set_size(s->right_tab, 26, 48);
        cic_style_flat(s->right_tab, th->split_top, th->split_bot, 1, th->arc_mid, 12);
        lv_obj_center(cic_mk_label(s->right_tab, "+", &lv_font_montserrat_20, th->title_dim));

        /* Right Split-Screen content (5 sharp 0px bevelled metallic bars) */
        s->split = lv_obj_create(s->scr);
        lv_obj_set_pos(s->split, 860, hdr_h);
        lv_obj_set_size(s->split, 392, height - hdr_h);
        lv_obj_set_style_bg_opa(s->split, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(s->split, 0, 0);
        lv_obj_set_style_pad_all(s->split, 0, 0);
        lv_obj_clear_flag(s->split, LV_OBJ_FLAG_SCROLLABLE);

        for (i = 0; i < 5; ++i) {
            int ry = 8 + i * 82;
            s->sp_name[i] = cic_mk_label(s->split, "", &lv_font_montserrat_14, 0xD2CFC7u);
            lv_obj_set_pos(s->sp_name[i], 10, ry + 10);

            s->sp_val[i] = cic_mk_label(s->split, "--", &lv_font_montserrat_20, CIC_COL_TEXT_DAY);
            lv_obj_set_pos(s->sp_val[i], 158, ry + 6);
            lv_obj_set_width(s->sp_val[i], 220);
            lv_obj_set_style_text_align(s->sp_val[i], LV_TEXT_ALIGN_RIGHT, 0);

            s->sp_peak[i] = cic_mk_label(s->split, "", &lv_font_montserrat_14, 0x858178u);
            lv_obj_set_pos(s->sp_peak[i], 158, ry + 29);
            lv_obj_set_width(s->sp_peak[i], 220);
            lv_obj_set_style_text_align(s->sp_peak[i], LV_TEXT_ALIGN_RIGHT, 0);

            s->sp_bar[i] = lv_bar_create(s->split);
            lv_obj_set_pos(s->sp_bar[i], 10, ry + 52);
            lv_obj_set_size(s->sp_bar[i], 368, 12);
            lv_obj_set_style_bg_color(s->sp_bar[i], cic_col(0x060605u), 0);
            lv_obj_set_style_bg_grad_color(s->sp_bar[i], cic_col(0x191816u), 0);
            lv_obj_set_style_bg_grad_dir(s->sp_bar[i], LV_GRAD_DIR_VER, 0);
            lv_obj_set_style_bg_opa(s->sp_bar[i], LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(s->sp_bar[i], 1, 0);
            lv_obj_set_style_border_color(s->sp_bar[i], cic_col(0x3B3934u), 0);
            lv_obj_set_style_radius(s->sp_bar[i], 0, 0);
            cic_set_bar_tone(s->sp_bar[i], 0, CIC_DEFAULT_THEME);

            if (i < 4) {
                s->sp_div[i] = lv_obj_create(s->split);
                lv_obj_set_pos(s->sp_div[i], 10, ry + 80);
                lv_obj_set_size(s->sp_div[i], 368, 1);
                cic_style_flat(s->sp_div[i], CIC_COL_HAIRLINE, CIC_COL_HAIRLINE, 0, CIC_COL_HAIRLINE, 0);
            }
        }
    } else {
        s->clock_box = lv_obj_create(s->hdr_main);
        lv_obj_set_size(s->clock_box, 98, 26);
        lv_obj_align(s->clock_box, LV_ALIGN_RIGHT_MID, -16, 0);
        cic_style_flat(s->clock_box, 0x050504u, 0x11100Eu, 1, 0x3C3830u, 2);
        s->clock_lbl = cic_mk_label(s->clock_box, "--:--", &lv_font_montserrat_14, 0xD9D6CEu);
        lv_obj_center(s->clock_lbl);
    }

    /* Compact vertical left toolbar (toolbarHmiState) */
    tb_x = s->wide ? 110 : 82;
    tb_w = s->wide ? 42 : 38;
    for (i = 0; i < 4; ++i) {
        s->tb_btns[i] = lv_obj_create(s->scr);
        lv_obj_set_pos(s->tb_btns[i], tb_x, 78 + i * (s->wide ? 48 : 44));
        lv_obj_set_size(s->tb_btns[i], tb_w, s->wide ? 44 : 42);
        s->tb_lbls[i] = cic_mk_label(s->tb_btns[i], tb_txt[i], &lv_font_montserrat_14, 0xB8B5ACu);
        lv_obj_center(s->tb_lbls[i]);
    }
    return 0;
}

static inline void cic_shell_finalize_zorder(CicOemShell *s, const char *med_icon)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[CIC_DEFAULT_THEME];
    int i, d = s->med_r * 2, dw = s->wide ? 446 : 380;
    (void)med_icon; /* Authentic BMW medallion shows clean glossy sphere + <  > arrows */

    s->medallion = lv_obj_create(s->scr);
    lv_obj_set_pos(s->medallion, s->med_cx - s->med_r, s->med_cy - s->med_r);
    lv_obj_set_size(s->medallion, d, d);
    cic_style_flat(s->medallion, 0x282A2Eu, 0x050506u, 5, 0xD6D9DEu, LV_RADIUS_CIRCLE);
    lv_obj_set_style_outline_width(s->medallion, 5, 0);
    lv_obj_set_style_outline_color(s->medallion, cic_col(th->arc_mid), 0);
    s->med_arrows = cic_mk_label(s->medallion, "<    >", &lv_font_montserrat_14, 0xEAEAE6u);
    lv_obj_center(s->med_arrows);

    s->conn_line = lv_line_create(s->scr);
    lv_obj_set_style_line_width(s->conn_line, 2, 0);
    lv_obj_set_style_line_color(s->conn_line, cic_col(CIC_COL_ORANGE), 0);
    lv_obj_set_style_line_rounded(s->conn_line, 1, 0);

    s->conn_dot = lv_obj_create(s->scr);
    lv_obj_set_size(s->conn_dot, 7, 7);
    cic_style_flat(s->conn_dot, CIC_COL_ORANGE, CIC_COL_ORANGE, 0, CIC_COL_ORANGE, LV_RADIUS_CIRCLE);

    /* Slide-over Options Drawer (created LAST for z-order) */
    s->opt_drawer = lv_obj_create(s->scr);
    lv_obj_set_pos(s->opt_drawer, s->w - dw, 50);
    lv_obj_set_size(s->opt_drawer, dw, s->h - 50);
    cic_style_flat(s->opt_drawer, 0x121110u, 0x0A0908u, 2, th->arc_mid, 0);
    lv_obj_set_style_border_side(s->opt_drawer, LV_BORDER_SIDE_LEFT, 0);

    s->opt_hdr = lv_obj_create(s->opt_drawer);
    lv_obj_set_pos(s->opt_hdr, 0, 0);
    lv_obj_set_size(s->opt_hdr, dw, 46);
    cic_style_flat(s->opt_hdr, th->hdr_top, th->hdr_bot, 1, th->hdr_line, 0);
    lv_obj_set_style_border_side(s->opt_hdr, LV_BORDER_SIDE_BOTTOM, 0);

    s->opt_hdr_lbl = cic_mk_label(s->opt_hdr, "Options", &lv_font_montserrat_20, th->title);
    lv_obj_set_pos(s->opt_hdr_lbl, 20, 11);

    for (i = 0; i < 5; ++i) {
        s->opt_row[i] = lv_obj_create(s->opt_drawer);
        lv_obj_set_pos(s->opt_row[i], 14, 60 + i * 62);
        lv_obj_set_size(s->opt_row[i], dw - 28, 56);
        s->opt_name[i] = cic_mk_label(s->opt_row[i], "", &lv_font_montserrat_20, 0xEAE8E2u);
        lv_obj_align(s->opt_name[i], LV_ALIGN_LEFT_MID, 14, 0);
        s->opt_val[i] = cic_mk_label(s->opt_row[i], "", &lv_font_montserrat_14, th->title);
        lv_obj_align(s->opt_val[i], LV_ALIGN_RIGHT_MID, -14, 0);
    }
    lv_obj_add_flag(s->opt_drawer, LV_OBJ_FLAG_HIDDEN);
}

static inline void cic_shell_update_clock(CicOemShell *s)
{
    uint32_t sec = cfw_unix_time();
    uint32_t mins = (sec / 60u) % 1440u;
    char buf[16];
    if (!s->clock_lbl || mins == s->clock_last_min) return;
    s->clock_last_min = mins;
    snprintf(buf, sizeof buf, "%02u:%02u", (unsigned)(mins / 60u), (unsigned)(mins % 60u));
    lv_label_set_text(s->clock_lbl, buf);
}

/* Position the signature BMW #E84210 elbow connector + rim anchor dot */
static inline void cic_shell_point_connector(CicOemShell *s, int target_x, int target_y, int visible)
{
    int i, start_x, start_y, elbow_x, hide_tb;
    if (!s->conn_line || !s->conn_dot) return;
    if (!visible) {
        lv_obj_add_flag(s->conn_line, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s->conn_dot, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    /* When pointing directly at a BMW list row, hide the mini left toolbar so
     * the #E84210 elbow connector runs cleanly over empty background like OEM CIC. */
    hide_tb = (target_x > 150);
    for (i = 0; i < 4; ++i) {
        if (!s->tb_btns[i]) continue;
        if (hide_tb) lv_obj_add_flag(s->tb_btns[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(s->tb_btns[i], LV_OBJ_FLAG_HIDDEN);
    }
    start_x = s->med_cx + s->med_r - 2;
    start_y = s->med_cy + cic_clamp((target_y - s->med_cy) / 3, -34, 34);
    elbow_x = target_x - 16;
    if (elbow_x < start_x + 4) elbow_x = start_x + 4;

    s->conn_pts[0].x = (lv_coord_t)start_x;
    s->conn_pts[0].y = (lv_coord_t)start_y;
    s->conn_pts[1].x = (lv_coord_t)elbow_x;
    s->conn_pts[1].y = (lv_coord_t)target_y;
    s->conn_pts[2].x = (lv_coord_t)target_x;
    s->conn_pts[2].y = (lv_coord_t)target_y;
    lv_line_set_points(s->conn_line, s->conn_pts, 3);
    lv_obj_set_pos(s->conn_dot, start_x - 3, start_y - 3);
    lv_obj_clear_flag(s->conn_line, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s->conn_dot, LV_OBJ_FLAG_HIDDEN);
}

static inline void cic_shell_update_toolbar(CicOemShell *s, int tb_idx, int active_view,
                                            int options_open, int theme_idx, int night_mode)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[theme_idx % CIC_OEM_THEME_COUNT];
    int i, btn_h = s->wide ? 48 : 44, tb_x = s->wide ? 110 : 82;
    int target_y = 78 + tb_idx * btn_h + (s->wide ? 22 : 21);

    for (i = 0; i < 4; ++i) {
        int focused = (!options_open && tb_idx == i);
        int active = ((i == 0 && active_view == 0) || (i == 1 && active_view == 1) || (i == 3 && options_open));
        if (focused) {
            cic_style_flat(s->tb_btns[i], 0x221610u, 0x0A0807u, 2, CIC_COL_ORANGE, 2);
            lv_obj_set_style_text_color(s->tb_lbls[i], cic_col(night_mode ? CIC_COL_AMBER_NIGHT : 0xFFFFFFu), 0);
        } else {
            lv_obj_set_style_bg_opa(s->tb_btns[i], LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(s->tb_btns[i], 1, 0);
            lv_obj_set_style_border_color(s->tb_btns[i], cic_col(th->split_line), 0);
            lv_obj_set_style_border_side(s->tb_btns[i], LV_BORDER_SIDE_BOTTOM, 0);
            lv_obj_set_style_radius(s->tb_btns[i], 0, 0);
            lv_obj_set_style_text_color(s->tb_lbls[i], cic_col(active ? th->title : 0x9C988Eu), 0);
        }
    }
    cic_shell_point_connector(s, tb_x, target_y, !options_open);
}

static inline void cic_shell_update_options(CicOemShell *s, int open, int opt_idx,
                                            const char *const names[5], const char *const vals[5],
                                            int theme_idx, int night_mode)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[theme_idx % CIC_OEM_THEME_COUNT];
    int i;
    if (!s->opt_drawer) return;
    if (!open) {
        lv_obj_add_flag(s->opt_drawer, LV_OBJ_FLAG_HIDDEN);
        if (s->wide) {
            if (s->split_badge) lv_obj_clear_flag(s->split_badge, LV_OBJ_FLAG_HIDDEN);
            if (s->right_tab) lv_obj_clear_flag(s->right_tab, LV_OBJ_FLAG_HIDDEN);
            if (s->scroll_track) lv_obj_clear_flag(s->scroll_track, LV_OBJ_FLAG_HIDDEN);
            if (s->scroll_thumb) lv_obj_clear_flag(s->scroll_thumb, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }
    if (s->wide) {
        if (s->split_badge) lv_obj_add_flag(s->split_badge, LV_OBJ_FLAG_HIDDEN);
        if (s->right_tab) lv_obj_add_flag(s->right_tab, LV_OBJ_FLAG_HIDDEN);
        if (s->scroll_track) lv_obj_add_flag(s->scroll_track, LV_OBJ_FLAG_HIDDEN);
        if (s->scroll_thumb) lv_obj_add_flag(s->scroll_thumb, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_clear_flag(s->opt_drawer, LV_OBJ_FLAG_HIDDEN);
    for (i = 0; i < 5; ++i) {
        int f = (i == opt_idx);
        lv_label_set_text(s->opt_name[i], names[i]);
        lv_label_set_text(s->opt_val[i], vals[i]);
        cic_oem_style_row(s->opt_row[i], f, theme_idx);
        lv_obj_set_style_text_color(s->opt_name[i], cic_col(f ? 0xFFFFFFu : (night_mode ? CIC_COL_AMBER_NIGHT : 0xEAE8E2u)), 0);
        lv_obj_set_style_text_color(s->opt_val[i], cic_col(f ? 0xFF9668u : (night_mode ? CIC_COL_AMBER_DIM : th->title)), 0);
    }
}

static inline void cic_shell_apply_theme(CicOemShell *s, int theme_idx, int night_mode)
{
    const CicOemTheme *th = &CIC_OEM_THEMES[theme_idx % CIC_OEM_THEME_COUNT];
    unsigned title_c = night_mode ? CIC_COL_AMBER_NIGHT : th->title;
    unsigned dim_c   = night_mode ? CIC_COL_AMBER_DIM   : th->title_dim;
    int i;

    cic_style_flat(s->scr, th->bg_top, th->bg_bot, 0, th->bg_bot, 0);
    cic_style_flat(s->left_bg, th->left_fill, th->bg_bot, 0, th->bg_bot, 0);
    for (i = 0; i < 5; ++i) {
        if (s->left_rings[i]) lv_obj_set_style_line_color(s->left_rings[i], cic_col(night_mode ? 0x3A2112u : th->ring_col), 0);
    }
    cic_style_flat(s->hdr_main, th->hdr_top, th->hdr_bot, 0, th->hdr_line, 0);
    cic_style_flat(s->hdr_line_top, th->arc_hi, th->arc_hi, 0, th->arc_hi, 0);
    lv_obj_set_style_bg_opa(s->hdr_line_top, LV_OPA_50, 0);
    cic_style_flat(s->hdr_line_bot, th->hdr_line, th->hdr_line, 0, th->hdr_line, 0);
    for (i = 0; i < 3; ++i) cic_style_flat(s->hdr_bars[i], title_c, title_c, 0, title_c, 0);
    lv_obj_set_style_text_color(s->hdr_title, cic_col(title_c), 0);
    lv_obj_set_style_text_color(s->hdr_sub, cic_col(dim_c), 0);
    lv_label_set_text(s->hdr_sub, night_mode ? "Nuit Ambre" : th->name);

    lv_obj_set_style_line_color(s->arc_left_mid, cic_col(th->arc_mid), 0);
    lv_obj_set_style_line_color(s->arc_left_hi, cic_col(th->arc_hi), 0);

    if (s->medallion) lv_obj_set_style_outline_color(s->medallion, cic_col(th->arc_mid), 0);
    if (s->wide) {
        cic_style_flat(s->hdr_split, th->split_top, th->split_bot, 0, th->split_line, 0);
        lv_obj_set_style_text_color(s->split_title, cic_col(dim_c), 0);
        lv_obj_set_style_text_color(s->split_src, cic_col(night_mode ? CIC_COL_AMBER_DIM : CIC_COL_MUTED_DAY), 0);
        lv_obj_set_style_line_color(s->arc_split_mid, cic_col(th->arc_mid), 0);
        lv_obj_set_style_line_color(s->arc_split_hi, cic_col(th->arc_hi), 0);
        if (s->scroll_thumb) lv_obj_set_style_line_color(s->scroll_thumb, cic_col(th->arc_mid), 0);
        lv_obj_set_style_border_color(s->split_badge, cic_col(th->arc_hi), 0);
        if (s->split_badge_lbl) lv_obj_set_style_text_color(s->split_badge_lbl, cic_col(dim_c), 0);
        cic_style_flat(s->right_tab, th->split_top, th->split_bot, 1, th->arc_mid, 12);
        lv_obj_set_style_text_color(lv_obj_get_child(s->right_tab, 0), cic_col(dim_c), 0);
        for (i = 0; i < 5; ++i) {
            if (s->sp_name[i]) lv_obj_set_style_text_color(s->sp_name[i], cic_col(night_mode ? 0xE29460u : 0xD2CFC7u), 0);
            if (s->sp_peak[i]) lv_obj_set_style_text_color(s->sp_peak[i], cic_col(night_mode ? 0xA8643Au : 0x858178u), 0);
        }
    }
    lv_obj_set_style_text_color(s->clock_lbl, cic_col(night_mode ? CIC_COL_AMBER_NIGHT : 0xD9D6CEu), 0);
    if (s->opt_drawer) {
        cic_style_flat(s->opt_drawer, 0x121110u, 0x0A0908u, 2, th->arc_mid, 0);
        lv_obj_set_style_border_side(s->opt_drawer, LV_BORDER_SIDE_LEFT, 0);
        cic_style_flat(s->opt_hdr, th->hdr_top, th->hdr_bot, 1, th->hdr_line, 0);
        lv_obj_set_style_border_side(s->opt_hdr, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_text_color(s->opt_hdr_lbl, cic_col(title_c), 0);
    }
}

static inline void cic_shell_set_split_row(CicOemShell *s, int i,
                                           const char *name, const char *val, const char *peak,
                                           int bar_val, int mn, int mx, int tone,
                                           int theme_idx, int night_mode)
{
    unsigned vcol = night_mode ? CIC_COL_AMBER_NIGHT : CIC_COL_TEXT_DAY;
    if (!s->wide || i < 0 || i >= 5 || !s->sp_name[i]) return;
    /* Restrained authentic BMW value colors (no neon lime) */
    if (tone == 1)      vcol = 0x8EC0EAu;
    else if (tone == 2) vcol = CIC_TXT_ALERT;
    else if (tone == 3) vcol = CIC_TXT_OK;
    else if (tone == 4) vcol = CIC_TXT_WARN;
    else if (tone == -1) vcol = CIC_COL_DIM_DAY;

    lv_label_set_text(s->sp_name[i], name);
    lv_label_set_text(s->sp_val[i], val);
    lv_obj_set_style_text_color(s->sp_val[i], cic_col(vcol), 0);
    lv_label_set_text(s->sp_peak[i], peak ? peak : "");
    lv_bar_set_range(s->sp_bar[i], mn, mx);
    lv_bar_set_value(s->sp_bar[i], cic_clamp(bar_val, mn, mx), LV_ANIM_OFF);
    cic_set_bar_tone(s->sp_bar[i], tone < 0 ? 0 : tone, theme_idx);
}

#endif /* CIC_OEM_UI_H */
