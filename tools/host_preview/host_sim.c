/*
 * host_sim.c â€” Instant Native Windows Win32 + LVGL 8.3.11 Simulator for BMW CIC CFW Apps.
 *
 * Implements the CFW V1 app API (<cicfw/app.h>) in-process so any apps/<name>/app.c
 * runs pixel-identically at 1280x480 or 800x480 without booting QEMU/IDEmu.
 *
 * Modes:
 *   --live                      Interactive Win32 GDI window (60 FPS)
 *   --dump <out.bmp>            Headless scripted run, writes 32-bit BMP screenshot
 *   --steps "tick:1500,key:cw"  Scripted timeline for --dump
 *   --width <w> --height <h>    Screen size (default 1280x480)
 *   --app-id <id>               App ID for CFW_DATA / CFW_USB folders
 *   --data-dir <path>           Persistence root for CFW_DATA
 *   --usb-dir <path>            Persistence root for CFW_USB
 *   --no-ecu                    Simulate offline vehicle bus (ECU queries return -1)
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include <cicfw/app.h>
#include <lvgl/lvgl.h>

#define MAX_W 1280
#define MAX_H 480

static int g_w = 1280;
static int g_h = 480;
static int g_live = 0;
static int g_no_ecu = 0;
static int g_exit_req = 0;
static int g_fullscreen = 1;
static int g_own_back = 0;
static const char *g_dump_path = NULL;
static const char *g_steps = "tick:2000";
static char g_app_id[64] = "cic-preview-app";
static char g_data_dir[MAX_PATH] = "fs_data";
static char g_usb_dir[MAX_PATH] = "fs_usb";

static uint32_t g_fb[MAX_W * MAX_H];
static lv_disp_draw_buf_t g_draw_buf;
static lv_color_t g_buf1[MAX_W * 64];
static lv_disp_drv_t g_disp_drv;

static CRITICAL_SECTION g_lock;
static uint32_t g_virt_ms = 1200;
static uint32_t g_unix_base = 1798650000u; /* ~2026-12-30 */
static const CfwApp *g_app = NULL;
static volatile int g_sim_ecu_dtc_cleared = 0;

/* Optional Check Control fixed notice banner preview (for Mini View & alerts) */
static lv_obj_t *g_notice_bar = NULL;
static lv_obj_t *g_notice_lbl = NULL;
static char g_notice_txt[128];
static int g_notice_active = 0;
static int g_notice_fixed = 0;
static uint32_t g_notice_expire_ms = 0;

/* Deferred job queue (runs synchronously in --dump; right after tick in --live) */
#define MAX_JOBS 32
typedef struct {
    CfwJobFn work;
    CfwJobFn done;
    void *arg;
} SimJob;
static SimJob g_jobs[MAX_JOBS];
static int g_job_head = 0, g_job_tail = 0;

/* ---- Helpers ---- */
static void mkdir_p(const char *path)
{
    char tmp[MAX_PATH];
    size_t i, len;
    snprintf(tmp, sizeof tmp, "%s", path);
    len = strlen(tmp);
    for (i = 1; i < len; ++i) {
        if (tmp[i] == '\\' || tmp[i] == '/') {
            char c = tmp[i];
            tmp[i] = '\0';
            if (strlen(tmp) > 2 || tmp[1] != ':') _mkdir(tmp);
            tmp[i] = c;
        }
    }
    _mkdir(tmp);
}

static int valid_name(const char *name)
{
    size_t i, len;
    if (!name) return 0;
    len = strlen(name);
    if (len < 1 || len > 63) return 0;
    for (i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'))
            return 0;
    }
    return 1;
}

static int file_path(int where, const char *name, char *out, size_t cap)
{
    const char *root = g_data_dir;
    int n;
    if (!valid_name(name)) return -1;
    if (where == CFW_USB) root = g_usb_dir;
    else if (where == CFW_ASSET) root = g_data_dir;
    mkdir_p(root);
    n = snprintf(out, cap, "%s/%s", root, name);
    return (n > 0 && (size_t)n < cap) ? 0 : -1;
}

static void refresh_notice_overlay(void)
{
    lv_obj_t *top = lv_layer_top();
    if (!top) return;
    if (g_notice_active && !g_notice_fixed && g_virt_ms >= g_notice_expire_ms) {
        g_notice_active = 0;
        g_notice_txt[0] = '\0';
    }
    if (!g_notice_active || !g_notice_txt[0]) {
        if (g_notice_bar) lv_obj_add_flag(g_notice_bar, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!g_notice_bar) {
        g_notice_bar = lv_obj_create(top);
        lv_obj_set_size(g_notice_bar, 290, 26);
        lv_obj_align(g_notice_bar, LV_ALIGN_TOP_MID, -110, 8);
        lv_obj_set_style_bg_color(g_notice_bar, lv_color_hex(0x0B0C0Eu), 0);
        lv_obj_set_style_bg_opa(g_notice_bar, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(g_notice_bar, 1, 0);
        lv_obj_set_style_border_color(g_notice_bar, lv_color_hex(0xE8861Au), 0);
        lv_obj_set_style_radius(g_notice_bar, 3, 0);
        lv_obj_set_style_pad_all(g_notice_bar, 0, 0);
        lv_obj_clear_flag(g_notice_bar, LV_OBJ_FLAG_SCROLLABLE);

        g_notice_lbl = lv_label_create(g_notice_bar);
        lv_obj_set_style_text_font(g_notice_lbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(g_notice_lbl, lv_color_hex(0xFFB366u), 0);
        lv_obj_center(g_notice_lbl);
    }
    lv_label_set_text(g_notice_lbl, g_notice_txt);
    lv_obj_clear_flag(g_notice_bar, LV_OBJ_FLAG_HIDDEN);
}

static void pump_jobs(void)
{
    while (g_job_head != g_job_tail) {
        SimJob j = g_jobs[g_job_head];
        g_job_head = (g_job_head + 1) % MAX_JOBS;
        if (j.work) j.work(j.arg);
        if (j.done) j.done(j.arg);
    }
}

/* ---- CFW V1 App API Implementation ---- */
void cfw_log(const char *format, ...)
{
    va_list ap;
    printf("[log %u] ", (unsigned)(g_virt_ms / 1000u));
    va_start(ap, format);
    vprintf(format, ap);
    va_end(ap);
    printf("\n");
    fflush(stdout);
}

uint32_t cfw_time_ms(void) { return g_virt_ms; }
uint32_t cfw_unix_time(void) { return g_unix_base + g_virt_ms / 1000u; }
const char *cfw_app_id(void) { return g_app_id; }
void cfw_exit(void) { g_exit_req = 1; cfw_log("cfw_exit()"); }

int cfw_job(CfwJobFn work, CfwJobFn done, void *arg)
{
    int next = (g_job_tail + 1) % MAX_JOBS;
    if (next == g_job_head) return -1;
    g_jobs[g_job_tail].work = work;
    g_jobs[g_job_tail].done = done;
    g_jobs[g_job_tail].arg = arg;
    g_job_tail = next;
    return 0;
}

int cfw_job_cancelled(void) { return g_exit_req; }
void cfw_sleep_ms(uint32_t ms) { (void)ms; }
void cfw_lock(void) { EnterCriticalSection(&g_lock); }
void cfw_unlock(void) { LeaveCriticalSection(&g_lock); }

long cfw_file_size(int where, const char *name)
{
    char p[MAX_PATH];
    struct _stat st;
    if (file_path(where, name, p, sizeof p) != 0) return -1;
    if (_stat(p, &st) != 0) return -1;
    return (long)st.st_size;
}

long cfw_file_read(int where, const char *name, uint32_t offset, void *buffer, uint32_t size)
{
    char p[MAX_PATH];
    FILE *f;
    size_t n;
    if (file_path(where, name, p, sizeof p) != 0) return -1;
    f = fopen(p, "rb");
    if (!f) return -1;
    fseek(f, (long)offset, SEEK_SET);
    n = fread(buffer, 1, size, f);
    fclose(f);
    return (long)n;
}

int cfw_file_write(int where, const char *name, const void *bytes, uint32_t size)
{
    char p[MAX_PATH];
    FILE *f;
    size_t n;
    if (file_path(where, name, p, sizeof p) != 0) return -1;
    f = fopen(p, "wb");
    if (!f) return -1;
    n = size ? fwrite(bytes, 1, size, f) : 0;
    fclose(f);
    return n == size ? 0 : -1;
}

int cfw_file_append(int where, const char *name, const void *bytes, uint32_t size)
{
    char p[MAX_PATH];
    FILE *f;
    size_t n;
    if (file_path(where, name, p, sizeof p) != 0) return -1;
    f = fopen(p, "ab");
    if (!f) return -1;
    n = size ? fwrite(bytes, 1, size, f) : 0;
    fclose(f);
    return n == size ? 0 : -1;
}

int cfw_file_remove(int where, const char *name)
{
    char p[MAX_PATH];
    if (file_path(where, name, p, sizeof p) != 0) return -1;
    return remove(p) == 0 ? 0 : -1;
}

int cfw_car_ready(CfwCarReply *reply)
{
    if (reply) {
        memset(reply, 0, sizeof *reply);
        if (g_no_ecu) {
            reply->nrc = CFW_CAR_OPEN + 1u;
            memcpy(reply->bytes, "preview offline", 15);
            reply->size = 15;
            return -1;
        }
        memcpy(reply->bytes, "sim ok", 6);
        reply->size = 6;
    }
    return g_no_ecu ? -1 : 0;
}

int cfw_car_identify_all(unsigned target, const CfwCarStep *request, CfwCarIdent *out, unsigned max,
                         uint32_t response_ms, uint32_t idle_ms)
{
    static const uint8_t ecus[] = { 0x12, 0x18, 0x29, 0x60, 0x63, 0x00 };
    unsigned i, n = 0;
    (void)target; (void)request; (void)response_ms; (void)idle_ms;
    if (g_no_ecu) return -1;
    if (!out) return 0;
    for (i = 0; i < sizeof(ecus) && n < max; ++i) {
        memset(&out[n], 0, sizeof out[n]);
        out[n].source = ecus[i];
        out[n].size = 4;
        out[n].bytes[0] = 0x5A;
        out[n].bytes[1] = 0x80;
        out[n].bytes[2] = ecus[i];
        out[n].bytes[3] = 0x01;
        n++;
    }
    return (int)n;
}

int cfw_car_query(unsigned ecu, const CfwCarStep *steps, unsigned count,
                  uint32_t max_age_ms, uint32_t timeout_ms, CfwCarReply *reply)
{
    double t = (double)g_virt_ms * 0.001;
    (void)max_age_ms; (void)timeout_ms;
    if (!reply) return -1;
    memset(reply, 0, sizeof *reply);
    if (g_no_ecu) {
        reply->nrc = CFW_CAR_OPEN + 1u;
        memcpy(reply->bytes, "no bus", 6);
        reply->size = 6;
        return -1;
    }
    if (!steps || count == 0 || !steps[count - 1].bytes || steps[count - 1].size < 1) return -1;

    const uint8_t *req = steps[count - 1].bytes;
    uint32_t rsz = steps[count - 1].size;

    /* 0x2C 0x10 DID_hi DID_lo â€” live word telemetry on 0x12 */
    if (ecu == 0x12u && rsz >= 4 && req[0] == 0x2Cu && req[1] == 0x10u) {
        unsigned did = ((unsigned)req[2] << 8) | req[3];
        int val = 0;
        if (did == 0x0001u) val = 480 + 910; /* 91.0 C coolant */
        else if (did == 0x0005u) val = 2400 + (int)(1800.0 * (0.5 + 0.5 * sin(t * 0.7)));
        else if (did == 0x000Au) val = 1000 + 800 + (int)(900.0 * sin(t * 0.7));
        else if (did == 0x000Du) val = 1420; /* 14.2 V */
        else if (did == 0x0010u) val = 480 + 980; /* 98.0 C oil */
        else if (did == 0x0011u) val = 480 + 340; /* 34.0 C IAT */
        reply->bytes[0] = 0x6Cu;
        reply->bytes[1] = 0x10u;
        reply->bytes[2] = (uint8_t)((val >> 8) & 0xFF);
        reply->bytes[3] = (uint8_t)(val & 0xFF);
        reply->size = 4;
        return 0;
    }

    /* Clear faults (0x14 FF FF) */
    if (req[0] == 0x14u) {
        g_sim_ecu_dtc_cleared = 1;
        reply->bytes[0] = 0x54u;
        reply->size = 1;
        return 0;
    }

    /* Read fault memory (0x18 00 FF 00) */
    if (req[0] == 0x18u) {
        reply->bytes[0] = 0x58u;
        if (g_sim_ecu_dtc_cleared) {
            reply->bytes[1] = 0;
            reply->size = 2;
            return 0;
        }
        if (ecu == 0x12u) {
            reply->bytes[1] = 2;
            reply->bytes[2] = 0x48; reply->bytes[3] = 0x0A; reply->bytes[4] = 0x61;
            reply->bytes[5] = 0x45; reply->bytes[6] = 0x07; reply->bytes[7] = 0x20;
            reply->size = 8;
        } else if (ecu == 0x29u) {
            reply->bytes[1] = 1;
            reply->bytes[2] = 0x5D; reply->bytes[3] = 0xF0; reply->bytes[4] = 0x21;
            reply->size = 5;
        } else if (ecu == 0x60u) {
            reply->bytes[1] = 1;
            reply->bytes[2] = 0xA5; reply->bytes[3] = 0x59; reply->bytes[4] = 0x20;
            reply->size = 5;
        } else {
            reply->bytes[1] = 0;
            reply->size = 2;
        }
        return 0;
    }

    reply->nrc = 0x11;
    return 1;
}

int cfw_hmi_rows(const char *const *rows, unsigned count)
{
    unsigned i;
    printf("[hmi rows] %u row(s)\n", count);
    for (i = 0; i < count && rows && rows[i]; ++i) {
        printf("  %u: %s\n", i, rows[i]);
    }
    return 0;
}

int cfw_hmi_form(const CicFwHmiRowV1 *rows, uint32_t count)
{
    (void)rows; (void)count;
    return 0;
}

void cfw_hmi_own_back(int on) { g_own_back = on != 0; (void)g_own_back; }

int cfw_hmi_fullscreen(int on)
{
    g_fullscreen = on != 0;
    cfw_log("cfw_hmi_fullscreen(%d)", g_fullscreen);
    if (g_app && g_app->visible) g_app->visible(g_fullscreen);
    return 0;
}

int cfw_hmi_page(const CicFwHmiPageV1 *page) { (void)page; return 0; }
int cfw_hmi_screen(const CicFwHmiScreenV1 *screen) { (void)screen; return 0; }
int cfw_hmi_options(const CicFwHmiOptionsV1 *options) { (void)options; return 0; }
int cfw_hmi_popup(const CicFwHmiPopupV1 *popup) { (void)popup; return 0; }

int cfw_hmi_notice(const char *text, uint32_t ms, uint32_t style)
{
    (void)style;
    if (!text || !text[0]) {
        g_notice_active = 0;
        g_notice_txt[0] = '\0';
        refresh_notice_overlay();
        return 0;
    }
    snprintf(g_notice_txt, sizeof g_notice_txt, "%s", text);
    g_notice_active = 1;
    g_notice_fixed = (ms == CICFW_NOTICE_FIXED);
    g_notice_expire_ms = g_virt_ms + (ms < 2000u ? 2000u : ms);
    refresh_notice_overlay();
    return 0;
}

uint32_t cfw_hmi_features(void)
{
    return CICFW_HOST_CAP_KEY | CICFW_HOST_CAP_VISIBILITY | CICFW_HOST_CAP_HMI_PAGE |
           CICFW_HOST_CAP_HMI_SCREEN | CICFW_HOST_CAP_HMI_OPTIONS | CICFW_HOST_CAP_HMI_POPUP |
           CICFW_HOST_CAP_HMI_NOTICE | CICFW_HOST_CAP_HMI_NOTICE_FIXED | CICFW_HOST_CAP_HMI_FORM;
}

/* ---- LVGL Display Flush ---- */
static void disp_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    int32_t y, x;
    for (y = area->y1; y <= area->y2; ++y) {
        if (y < 0 || y >= g_h) { color_p += (area->x2 - area->x1 + 1); continue; }
        for (x = area->x1; x <= area->x2; ++x) {
            if (x >= 0 && x < g_w) {
                g_fb[y * g_w + x] = color_p->full;
            }
            color_p++;
        }
    }
    lv_disp_flush_ready(drv);
}

static void step_sim(uint32_t ms)
{
    uint32_t left = ms;
    while (left > 0) {
        uint32_t dt = left > 20u ? 20u : left;
        g_virt_ms += dt;
        lv_tick_inc(dt);
        if (g_app && g_app->tick) g_app->tick(dt);
        pump_jobs();
        refresh_notice_overlay();
        lv_timer_handler();
        left -= dt;
    }
}

static void send_key_ev(uint32_t key, int pressed)
{
    CicFwKeyEventV1 ev;
    if (!g_app || !g_app->key) return;
    ev.struct_size = sizeof ev;
    ev.key = key;
    ev.steps = 1;
    ev.pressed = pressed ? 1u : 0u;
    g_app->key(&ev);
}

static void send_key_tap(uint32_t key)
{
    send_key_ev(key, 1);
    step_sim(40);
    send_key_ev(key, 0);
    step_sim(80);
}

static uint32_t parse_key_name(const char *s)
{
    if (_stricmp(s, "push") == 0) return CICFW_KEY_PUSH;
    if (_stricmp(s, "back") == 0) return CICFW_KEY_BACK;
    if (_stricmp(s, "up") == 0) return CICFW_KEY_UP;
    if (_stricmp(s, "down") == 0) return CICFW_KEY_DOWN;
    if (_stricmp(s, "left") == 0) return CICFW_KEY_LEFT;
    if (_stricmp(s, "right") == 0) return CICFW_KEY_RIGHT;
    if (_stricmp(s, "cw") == 0) return CICFW_KEY_CW;
    if (_stricmp(s, "ccw") == 0) return CICFW_KEY_CCW;
    return 0;
}

static void run_steps(const char *steps)
{
    char buf[1024];
    char *tok;
    if (!steps || !steps[0]) return;
    snprintf(buf, sizeof buf, "%s", steps);
    tok = strtok(buf, ",");
    while (tok) {
        if (strncmp(tok, "tick:", 5) == 0) {
            int ms = atoi(tok + 5);
            if (ms > 0) step_sim((uint32_t)ms);
        } else if (strncmp(tok, "key:", 4) == 0) {
            uint32_t k = parse_key_name(tok + 4);
            if (k) send_key_tap(k);
        } else if (strncmp(tok, "rot:", 4) == 0) {
            int n = atoi(tok + 4), i;
            if (n > 0) for (i = 0; i < n; ++i) send_key_tap(CICFW_KEY_CW);
            else for (i = 0; i < -n; ++i) send_key_tap(CICFW_KEY_CCW);
        }
        tok = strtok(NULL, ",");
    }
    /* One final pump/render */
    step_sim(60);
    lv_refr_now(NULL);
}

static int save_bmp(const char *path)
{
    FILE *f = fopen(path, "wb");
    BITMAPFILEHEADER bfh;
    BITMAPINFOHEADER bih;
    uint32_t row_bytes = (uint32_t)g_w * 4u;
    uint32_t img_bytes = row_bytes * (uint32_t)g_h;
    if (!f) return -1;
    memset(&bfh, 0, sizeof bfh);
    memset(&bih, 0, sizeof bih);
    bfh.bfType = 0x4D42;
    bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
    bfh.bfSize = bfh.bfOffBits + img_bytes;
    bih.biSize = sizeof(bih);
    bih.biWidth = g_w;
    bih.biHeight = -g_h; /* top-down */
    bih.biPlanes = 1;
    bih.biBitCount = 32;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = img_bytes;
    fwrite(&bfh, sizeof bfh, 1, f);
    fwrite(&bih, sizeof bih, 1, f);
    fwrite(g_fb, 1, img_bytes, f);
    fclose(f);
    return 0;
}

/* ---- Interactive Win32 GDI Window ---- */
static BITMAPINFO g_bmi;
static HWND g_hwnd = NULL;

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        StretchDIBits(hdc, 0, 0, g_w, g_h, 0, 0, g_w, g_h, g_fb, &g_bmi, DIB_RGB_COLORS, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_RETURN || wp == VK_SPACE) send_key_tap(CICFW_KEY_PUSH);
        else if (wp == VK_ESCAPE || wp == VK_BACK) send_key_tap(CICFW_KEY_BACK);
        else if (wp == VK_UP) send_key_tap(CICFW_KEY_CCW);
        else if (wp == VK_DOWN) send_key_tap(CICFW_KEY_CW);
        else if (wp == VK_LEFT) send_key_tap(CICFW_KEY_LEFT);
        else if (wp == VK_RIGHT) send_key_tap(CICFW_KEY_RIGHT);
        else if (wp == 'Q') PostQuitMessage(0);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_MOUSEWHEEL: {
        short d = GET_WHEEL_DELTA_WPARAM(wp);
        if (d > 0) send_key_tap(CICFW_KEY_CCW);
        else if (d < 0) send_key_tap(CICFW_KEY_CW);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static void run_live(void)
{
    WNDCLASSA wc;
    RECT rc;
    MSG msg;
    char title[192];
    DWORD last_tick;

    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "CICPreviewWnd";
    RegisterClassA(&wc);

    rc.left = 0; rc.top = 0; rc.right = g_w; rc.bottom = g_h;
    AdjustWindowRect(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);

    snprintf(title, sizeof title,
             "CIC Preview â€” %s (%dx%d) [Entree=Push | Molette/Haut/Bas=Rotation | Gauche/Droite=Tilt | Echap=Back]",
             g_app_id, g_w, g_h);

    g_hwnd = CreateWindowA("CICPreviewWnd", title,
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
                           CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
                           NULL, NULL, wc.hInstance, NULL);

    memset(&g_bmi, 0, sizeof g_bmi);
    g_bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    g_bmi.bmiHeader.biWidth = g_w;
    g_bmi.bmiHeader.biHeight = -g_h;
    g_bmi.bmiHeader.biPlanes = 1;
    g_bmi.bmiHeader.biBitCount = 32;
    g_bmi.bmiHeader.biCompression = BI_RGB;

    last_tick = GetTickCount();
    while (!g_exit_req) {
        DWORD now, dt;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { g_exit_req = 1; break; }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (g_exit_req) break;
        now = GetTickCount();
        dt = now - last_tick;
        if (dt >= 20u) {
            if (dt > 100u) dt = 100u;
            last_tick = now;
            g_virt_ms += dt;
            lv_tick_inc(dt);
            if (g_app && g_app->tick) g_app->tick(dt);
            pump_jobs();
            refresh_notice_overlay();
            lv_timer_handler();
            InvalidateRect(g_hwnd, NULL, FALSE);
        } else {
            Sleep(5);
        }
    }
}

int main(int argc, char **argv)
{
    int i;
    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--live") == 0) g_live = 1;
        else if (strcmp(argv[i], "--no-ecu") == 0) g_no_ecu = 1;
        else if (strcmp(argv[i], "--dump") == 0 && i + 1 < argc) g_dump_path = argv[++i];
        else if (strcmp(argv[i], "--steps") == 0 && i + 1 < argc) g_steps = argv[++i];
        else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) g_w = atoi(argv[++i]);
        else if (strcmp(argv[i], "--height") == 0 && i + 1 < argc) g_h = atoi(argv[++i]);
        else if (strcmp(argv[i], "--app-id") == 0 && i + 1 < argc) snprintf(g_app_id, sizeof g_app_id, "%s", argv[++i]);
        else if (strcmp(argv[i], "--data-dir") == 0 && i + 1 < argc) snprintf(g_data_dir, sizeof g_data_dir, "%s", argv[++i]);
        else if (strcmp(argv[i], "--usb-dir") == 0 && i + 1 < argc) snprintf(g_usb_dir, sizeof g_usb_dir, "%s", argv[++i]);
    }
    if (g_w < 320 || g_w > MAX_W) g_w = 1280;
    if (g_h < 240 || g_h > MAX_H) g_h = 480;

    InitializeCriticalSection(&g_lock);
    lv_init();
    lv_disp_draw_buf_init(&g_draw_buf, g_buf1, NULL, (uint32_t)(MAX_W * 64));
    lv_disp_drv_init(&g_disp_drv);
    g_disp_drv.hor_res = (lv_coord_t)g_w;
    g_disp_drv.ver_res = (lv_coord_t)g_h;
    g_disp_drv.flush_cb = disp_flush;
    g_disp_drv.draw_buf = &g_draw_buf;
    lv_disp_drv_register(&g_disp_drv);

    g_app = cfw_app_query();
    if (!g_app) {
        fprintf(stderr, "ERROR: cfw_app_query() returned NULL\n");
        return 1;
    }
    if (g_app->start && g_app->start() != 0) {
        fprintf(stderr, "ERROR: app->start() failed\n");
        return 2;
    }
    if (g_app->open && g_app->open(NULL, g_w, g_h) != 0) {
        fprintf(stderr, "ERROR: app->open() failed\n");
        return 3;
    }
    pump_jobs();
    lv_timer_handler();

    if (g_dump_path) {
        run_steps(g_steps);
        if (save_bmp(g_dump_path) != 0) {
            fprintf(stderr, "ERROR: failed to save BMP %s\n", g_dump_path);
            return 4;
        }
        printf("Saved BMP: %s (%dx%d)\n", g_dump_path, g_w, g_h);
    } else {
        run_live();
    }

    if (g_app->stop) g_app->stop();
    DeleteCriticalSection(&g_lock);
    return 0;
}
