#include "ui.h"
#include "fu_logo.h"

#include <dmaKit.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <gsKit.h>
#include <kernel.h>
#include <libpad.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tamtypes.h>

#include "mecha_ops.h"
#include "pad.h"

extern unsigned char font_disp[], font_med[], font_semi[], font_mono[];
extern unsigned int size_font_disp, size_font_med, size_font_semi, size_font_mono;

#define FB_W 640
#define FB_H 448

#define C_RGBA(r, g, b) \
    (0xff000000u | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))
#define C_HEX(rgb) C_RGBA(((rgb) >> 16) & 0xffu, ((rgb) >> 8) & 0xffu, (rgb) & 0xffu)

/* Dark Gray theme (CRT-friendly low-flicker palette) */
#define COL_OUTER    C_HEX(0x1c1d20)
#define COL_SHELL    C_HEX(0x25272b)
#define COL_CARD     C_HEX(0x2f3238)
#define COL_WHITE    C_HEX(0xf8fafc)
#define COL_FOOTER   C_HEX(0x212327)
#define COL_LINE     C_HEX(0x454952)
#define COL_SHADOW   C_HEX(0x141517)
#define COL_ACCENT   C_HEX(0x4c8bf5)
#define COL_SEL_BG   C_HEX(0x343c4d)
#define COL_TEXT     C_HEX(0xe8eaed)
#define COL_MUTED    C_HEX(0xa2a7b0)
#define COL_BADGE_BG C_HEX(0x393d45)
#define COL_BLUE_BG  C_HEX(0x24344f)
#define COL_BLUE_FG  C_HEX(0x7db0ff)
#define COL_OK_BG    C_HEX(0x1a3326)
#define COL_OK_BD    C_HEX(0x337d57)
#define COL_OK_FG    C_HEX(0x5ce091)
#define COL_WARN_BG  C_HEX(0x382b15)
#define COL_WARN_BD  C_HEX(0xa67c26)
#define COL_WARN_FG  C_HEX(0xfcc842)
#define COL_CRIT_BG  C_HEX(0x3b1f24)
#define COL_CRIT_BD  C_HEX(0xa13d4a)
#define COL_CRIT_FG  C_HEX(0xf87c7c)
#define COL_PURP_BG  C_HEX(0x2f2547)
#define COL_PURP_FG  C_HEX(0xc592ff)

typedef enum {
    SCR_MENU = 0,
    SCR_CONFIRM,
    SCR_PROGRESS,
    SCR_RESULT
} screen_t;

typedef enum {
    ACT_UNLOCK = 0,
    ACT_INSTALL = 1,
    ACT_RESTORE = 2
} action_t;

static GSGLOBAL *g_gs = NULL;
static GSTEXTURE g_tex;
static u32 *g_fb = NULL;

static FT_Library g_ft = NULL;
static FT_Face g_face_disp = NULL;
static FT_Face g_face_med = NULL;
static FT_Face g_face_semi = NULL;
static FT_Face g_face_mono = NULL;

static int g_sel = 0;
static logo_mode_t g_logo_mode = LOGO_MODE_SKIP;
static int g_region = 0; /* 0 = USA (default), 1 = Europe, ... */
static screen_t g_screen = SCR_MENU;
static action_t g_pending_act = ACT_UNLOCK;
static mecha_status_t g_st;

static int g_res_ok = 0;
static char g_res_title[64];
static char g_res_line1[128];
static char g_res_line2[128];

static int g_prog_pct = 0;
static char g_prog_title[64];
static char g_prog_step[96];

/* ---------- Pixel Drawing Helpers (OpenGate Installer Style) ---------- */

static inline uint32_t blend_px(uint32_t dst, uint32_t src, uint8_t a) {
    if (a == 0) return dst;
    if (a == 255) return src;
    uint32_t sr = src & 0xffu, sg = (src >> 8) & 0xffu, sb = (src >> 16) & 0xffu;
    uint32_t dr = dst & 0xffu, dg = (dst >> 8) & 0xffu, db = (dst >> 16) & 0xffu;
    uint32_t ia = 255u - a;
    uint32_t rr = (sr * a + dr * ia + 127u) / 255u;
    uint32_t gg = (sg * a + dg * ia + 127u) / 255u;
    uint32_t bb = (sb * a + db * ia + 127u) / 255u;
    return C_RGBA(rr, gg, bb);
}

static inline void put_px(int x, int y, uint32_t col, uint8_t a) {
    if (x < 0 || y < 0 || x >= FB_W || y >= FB_H) return;
    g_fb[y * FB_W + x] = blend_px(g_fb[y * FB_W + x], col, a);
}

static void fill_rect(int x, int y, int w, int h, uint32_t col) {
    int x0 = (x < 0) ? 0 : x;
    int y0 = (y < 0) ? 0 : y;
    int x1 = (x + w > FB_W) ? FB_W : (x + w);
    int y1 = (y + h > FB_H) ? FB_H : (y + h);
    for (int py = y0; py < y1; py++) {
        u32 *row = g_fb + py * FB_W;
        for (int px = x0; px < x1; px++) row[px] = col;
    }
}

static void fill_rect_alpha(int x, int y, int w, int h, uint32_t col, uint8_t a) {
    int x0 = (x < 0) ? 0 : x;
    int y0 = (y < 0) ? 0 : y;
    int x1 = (x + w > FB_W) ? FB_W : (x + w);
    int y1 = (y + h > FB_H) ? FB_H : (y + h);
    for (int py = y0; py < y1; py++)
        for (int px = x0; px < x1; px++)
            put_px(px, py, col, a);
}

static int rrect_cov(int px, int py, int x, int y, int w, int h, int r) {
    if (r <= 0) return 255;
    int cx, cy;
    if (px < x + r) cx = x + r;
    else if (px >= x + w - r) cx = x + w - r - 1;
    else return 255;

    if (py < y + r) cy = y + r;
    else if (py >= y + h - r) cy = y + h - r - 1;
    else return 255;

    int dx = px - cx, dy = py - cy;
    int d2 = dx * dx + dy * dy;
    int r_out = r * r;
    int r_in = (r > 1) ? (r - 1) * (r - 1) : 0;
    if (d2 <= r_in) return 255;
    if (d2 > r_out) return 0;
    return 140;
}

static void fill_round_rect(int x, int y, int w, int h, int r, uint32_t col) {
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (int py = y; py < y + h; py++)
        for (int px = x; px < x + w; px++) {
            int a = rrect_cov(px, py, x, y, w, h, r);
            if (a > 0) put_px(px, py, col, (uint8_t)a);
        }
}

static void stroke_round_rect(int x, int y, int w, int h, int r, int thick, uint32_t col) {
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    int ix = x + thick, iy = y + thick;
    int iw = w - thick * 2, ih = h - thick * 2;
    int ir = (r > thick) ? (r - thick) : 0;
    for (int py = y; py < y + h; py++) {
        for (int px = x; px < x + w; px++) {
            int outer = rrect_cov(px, py, x, y, w, h, r);
            if (outer == 0) continue;
            int inner = 0;
            if (iw > 0 && ih > 0 && px >= ix && px < ix + iw && py >= iy && py < iy + ih)
                inner = rrect_cov(px, py, ix, iy, iw, ih, ir);
            int cov = outer - inner;
            if (cov > 0) put_px(px, py, col, (uint8_t)cov);
        }
    }
}

static void draw_circle(int cx, int cy, int r, uint32_t col) {
    int r2 = r * r;
    int rin = (r > 1) ? (r - 1) * (r - 1) : 0;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= rin) put_px(cx + dx, cy + dy, col, 255);
            else if (d2 <= r2) put_px(cx + dx, cy + dy, col, 140);
        }
    }
}

static void draw_line_thick(int x0, int y0, int x1, int y1, int thick, uint32_t col) {
    int steps = abs(x1 - x0);
    if (abs(y1 - y0) > steps) steps = abs(y1 - y0);
    if (steps == 0) steps = 1;
    int rad = (thick > 1) ? (thick / 2) : 0;
    for (int i = 0; i <= steps; i++) {
        int px = x0 + ((x1 - x0) * i) / steps;
        int py = y0 + ((y1 - y0) * i) / steps;
        for (int dy = -rad; dy <= rad; dy++)
            for (int dx = -rad; dx <= rad; dx++)
                put_px(px + dx, py + dy, col, 255);
    }
}

/* ---------- Font & Text Rendering ---------- */

static uint32_t utf8_next(const char **p) {
    const uint8_t *s = (const uint8_t *)(*p);
    uint8_t c = s[0];
    if (c < 0x80u) { (*p)++; return c; }
    if ((c & 0xe0u) == 0xc0u && (s[1] & 0xc0u) == 0x80u) {
        (*p) += 2;
        return ((uint32_t)(c & 0x1fu) << 6) | (uint32_t)(s[1] & 0x3fu);
    }
    if ((c & 0xf0u) == 0xe0u && (s[1] & 0xc0u) == 0x80u && (s[2] & 0xc0u) == 0x80u) {
        (*p) += 3;
        return ((uint32_t)(c & 0x0fu) << 12) | ((uint32_t)(s[1] & 0x3fu) << 6) |
               (uint32_t)(s[2] & 0x3fu);
    }
    (*p)++;
    return '?';
}

static void draw_text(FT_Face face, int px_size, int x, int baseline_y, uint32_t col, const char *txt) {
    if (!face || !txt) return;
    FT_Set_Pixel_Sizes(face, 0, (FT_UInt)px_size);
    int pen_x = x;
    const char *p = txt;
    while (*p) {
        uint32_t cp = utf8_next(&p);
        if (cp == 0) break;
        if (FT_Load_Char(face, cp, FT_LOAD_RENDER) != 0) continue;
        FT_GlyphSlot g = face->glyph;
        FT_Bitmap *bm = &g->bitmap;
        int gx = pen_x + g->bitmap_left;
        int gy = baseline_y - g->bitmap_top;
        for (unsigned row = 0; row < bm->rows; row++) {
            const uint8_t *src = bm->buffer + row * (unsigned)bm->pitch;
            for (unsigned col_i = 0; col_i < bm->width; col_i++) {
                uint8_t a = src[col_i];
                if (a) put_px(gx + (int)col_i, gy + (int)row, col, a);
            }
        }
        pen_x += (int)(g->advance.x >> 6);
    }
}

static int measure_text(FT_Face face, int px_size, const char *txt) {
    if (!face || !txt) return 0;
    FT_Set_Pixel_Sizes(face, 0, (FT_UInt)px_size);
    int w = 0;
    const char *p = txt;
    while (*p) {
        uint32_t cp = utf8_next(&p);
        if (cp == 0) break;
        if (FT_Load_Char(face, cp, FT_LOAD_DEFAULT) != 0) continue;
        w += (int)(face->glyph->advance.x >> 6);
    }
    return w;
}

static void draw_text_centered(FT_Face face, int px_size, int cx, int baseline_y,
                               uint32_t col, const char *txt) {
    int w = measure_text(face, px_size, txt);
    draw_text(face, px_size, cx - w / 2, baseline_y, col, txt);
}

static void draw_pill(int x, int y, int h, uint32_t bg, uint32_t fg, const char *txt) {
    int tw = measure_text(g_face_semi, 10, txt);
    int w = tw + 14;
    fill_round_rect(x, y, w, h, h / 2, bg);
    draw_text(g_face_semi, 10, x + 7, y + h - 5, fg, txt);
}

static void draw_btn_icon(int x, int y, char type) {
    /* DualShock 2 dark circular face button with authentic PlayStation symbol colors */
    uint32_t fg = C_RGBA(0x6D, 0xA8, 0xFF);        /* Cross: PS Blue */
    if (type == 'S')      fg = C_RGBA(0xF0, 0x7A, 0xA8); /* Square: PS Pink */
    else if (type == 'O') fg = C_RGBA(0xF2, 0x64, 0x64); /* Circle: PS Red */
    else if (type == 'T') fg = C_RGBA(0x40, 0xD4, 0x9A); /* Triangle: PS Green */

    int cx = x + 9, cy = y + 9;
    draw_circle(cx, cy, 10, C_RGBA(0x16, 0x19, 0x20));
    draw_circle(cx, cy, 9,  C_RGBA(0x28, 0x2C, 0x36));
    if (type == 'X') {
        draw_line_thick(cx - 4, cy - 4, cx + 4, cy + 4, 1, fg);
        draw_line_thick(cx + 4, cy - 4, cx - 4, cy + 4, 1, fg);
    } else if (type == 'T') {
        draw_line_thick(cx, cy - 4, cx - 4, cy + 3, 1, fg);
        draw_line_thick(cx, cy - 4, cx + 4, cy + 3, 1, fg);
        draw_line_thick(cx - 4, cy + 3, cx + 4, cy + 3, 1, fg);
    } else if (type == 'S') {
        stroke_round_rect(cx - 4, cy - 4, 9, 9, 1, 1, fg);
    } else {
        for (int dy = -5; dy <= 5; dy++)
            for (int dx = -5; dx <= 5; dx++) {
                int d2 = dx * dx + dy * dy;
                if (d2 >= 16 && d2 <= 25) put_px(cx + dx, cy + dy, fg, 255);
            }
    }
}

/* PlayStation-style 3D isometric FU logo (44x44 RGBA) */
static void draw_header_logo(int x, int y) {
    for (unsigned py = 0; py < FU_LOGO_H; py++) {
        for (unsigned px = 0; px < FU_LOGO_W; px++) {
            const unsigned char *p = fu_logo_rgba + (py * FU_LOGO_W + px) * 4u;
            uint8_t a = p[3];
            if (a)
                put_px(x + (int)px, y + (int)py, C_RGBA(p[0], p[1], p[2]), a);
        }
    }
}

/* ---------- Shell & Screens ---------- */

static void draw_shell_frame(void) {
    fill_rect(0, 0, FB_W, FB_H, COL_OUTER);

    fill_round_rect(18, 14, 604, 424, 14, COL_SHADOW);
    fill_round_rect(18, 12, 604, 422, 14, COL_SHELL);
    stroke_round_rect(18, 12, 604, 422, 14, 1, COL_LINE);

    /* Header band */
    fill_round_rect(19, 13, 602, 64, 13, COL_CARD);
    fill_rect(19, 64, 602, 13, COL_CARD);
    fill_rect(19, 77, 602, 1, COL_LINE);

    draw_header_logo(30, 23);
    draw_text(g_face_disp, 19, 82, 42, COL_TEXT, "FORCE UNLOCK V3");
    draw_text(g_face_med, 10, 82, 58, COL_MUTED,
              "Supported MechaCon: 5.00-5.12, 6.00-6.12");

    /* Top-right status pill */
    uint32_t pill_bg = COL_OK_BG, pill_bd = COL_OK_BD, pill_fg = COL_OK_FG;
    char l1[56], l2[56];

    if (!g_st.rpc_ok) {
        pill_bg = COL_CRIT_BG; pill_bd = COL_CRIT_BD; pill_fg = COL_CRIT_FG;
        snprintf(l1, sizeof(l1), "MechaCon: RPC Error");
        snprintf(l2, sizeof(l2), "Restart console and retry");
    } else if (!g_st.supported) {
        pill_bg = COL_CRIT_BG; pill_bd = COL_CRIT_BD; pill_fg = COL_CRIT_FG;
        snprintf(l1, sizeof(l1), "MechaCon %02x.%02x \xc2\xb7 UNSUPPORTED", g_st.ver_hi, g_st.ver_lo);
        snprintf(l2, sizeof(l2), "Unsupported revision");
    } else {
        const char *mc_ver = (g_st.supported == 12) ? "5.00" : ((g_st.supported == 11) ? "5.02" : ((g_st.supported == 10) ? "5.04" : ((g_st.supported == 9) ? "5.06MX" : ((g_st.supported == 8) ? "5.06" : ((g_st.supported == 7) ? "5.12" : ((g_st.supported == 6) ? "6.04" : ((g_st.supported == 5) ? "6.02" : ((g_st.supported == 4) ? "6.00" : ((g_st.supported == 3) ? "6.06" : ((g_st.supported == 2) ? "6.12" : "6.10"))))))))));
        const char *st_lbl = NULL;
        if (g_st.state == MC_STATE_INSTALLED_288) st_lbl = "Installed V3";
        else if (g_st.state == MC_STATE_UNLOCKED) st_lbl = "Unlocked";
        else if (g_st.state == MC_STATE_STOCK) st_lbl = "Stock";
        if (!g_st.usb_ok) {
            pill_bg = COL_WARN_BG; pill_bd = COL_WARN_BD; pill_fg = COL_WARN_FG;
            if (g_st.cur_region[0])
                snprintf(l1, sizeof(l1), "MechaCon %s \xc2\xb7 OK \xc2\xb7 %s", mc_ver, g_st.cur_region);
            else
                snprintf(l1, sizeof(l1), "MechaCon %s \xc2\xb7 OK", mc_ver);
            if (st_lbl) snprintf(l2, sizeof(l2), "No USB \xc2\xb7 NVM: %s", st_lbl);
            else        snprintf(l2, sizeof(l2), "No USB");
        } else {
            if (g_st.cur_region[0])
                snprintf(l1, sizeof(l1), "MechaCon %s \xc2\xb7 OK \xc2\xb7 %s", mc_ver, g_st.cur_region);
            else
                snprintf(l1, sizeof(l1), "MechaCon %s \xc2\xb7 OK", mc_ver);
            if (st_lbl) snprintf(l2, sizeof(l2), "USB OK \xc2\xb7 NVM: %s", st_lbl);
            else        snprintf(l2, sizeof(l2), "USB OK");
        }
    }

    fill_round_rect(368, 25, 240, 40, 8, pill_bg);
    stroke_round_rect(368, 25, 240, 40, 8, 1, pill_bd);
    draw_circle(382, 38, 4, pill_fg);
    draw_text(g_face_semi, 11, 394, 42, COL_TEXT, l1);
    draw_text(g_face_med, 10, 394, 56, pill_fg, l2);

    /* Footer bar */
    fill_round_rect(19, 393, 602, 40, 13, COL_FOOTER);
    fill_rect(19, 393, 602, 12, COL_FOOTER);
    fill_rect(19, 392, 602, 1, COL_LINE);
}

static const char *logo_mode_footer_label(void) {
    if (g_logo_mode == LOGO_MODE_SKIP) return "Skip Logo: ON";
    if (g_logo_mode == LOGO_MODE_STOCK) return "Skip Logo: OFF";
    if (g_logo_mode == LOGO_MODE_MC0_BOOT) return "MC0 Boot: FU3.ELF (Exp)";
    return "Skip Logo: OFF Clean (Exp)";
}

static const char *logo_mode_badge_label(void) {
    if (g_logo_mode == LOGO_MODE_SKIP) return "Skip Logo: ON";
    if (g_logo_mode == LOGO_MODE_STOCK) return "Skip Logo: OFF";
    if (g_logo_mode == LOGO_MODE_MC0_BOOT) return "MC0 Boot: FU3.ELF (Exp)";
    return "Clean Logo (Exp)";
}

static void draw_footer_menu(void) {
    int fy = 404;
    const char *logo_lbl = logo_mode_footer_label();
    uint32_t logo_col = (g_logo_mode == LOGO_MODE_SKIP) ? COL_PURP_FG :
                        (g_logo_mode == LOGO_MODE_CLEAN || g_logo_mode == LOGO_MODE_MC0_BOOT) ? COL_OK_FG : COL_TEXT;
    char reg_lbl[32];

    draw_btn_icon(32, fy, 'X');
    draw_text(g_face_semi, 11, 54, fy + 13, COL_TEXT, "Select");

    draw_btn_icon(102, fy, 'S');
    draw_text(g_face_semi, 11, 124, fy + 13, logo_col, logo_lbl);

    int rx = 124 + measure_text(g_face_semi, 11, logo_lbl) + 14;
    draw_btn_icon(rx, fy, 'T');
    snprintf(reg_lbl, sizeof(reg_lbl), "Region: %s", mecha_region_name(g_region));
    draw_text(g_face_semi, 11, rx + 22, fy + 13, COL_BLUE_FG, reg_lbl);

    int bw = measure_text(g_face_mono, 10, FU_BUILD_STR);
    draw_text(g_face_mono, 10, 608 - bw, fy + 13, COL_MUTED, FU_BUILD_STR);
}

static void draw_menu_screen(void) {
    draw_shell_frame();
    draw_text(g_face_semi, 10, 38, 97, COL_MUTED, "2-STEP INSTALL");

    static const char *titles[3] = {
        "1. Full NVM Backup + Unlock",
        "2. Install Force Unlock V3",
        "Restore Original NVM"
    };
    static const char *badges[3] = {
        "Step 1 (Required)",
        "Step 2 (All-in-One)",
        "Recovery"
    };
    static const char *descs[3] = {
        "Saves verified 1024-B NVM backup to USB and unlocks WriteNVM (COLD reboot).",
        "Installs Force Unlock V3 + Retail-DEX (all regions, PS2 DVD/CD, PS1 CD).",
        "Restores original CEX/region & NVM from USB backup (192..236 & 256..511)."
    };

    for (int i = 0; i < 3; i++) {
        int cy = 107 + i * 92;
        int done1 = (i == 0 && g_st.state == MC_STATE_UNLOCKED);
        int selected = (g_sel == i && !done1);

        fill_round_rect(38, cy + 2, 564, 82, 10, COL_SHADOW);
        fill_round_rect(38, cy, 564, 82, 10,
                        done1 ? COL_OK_BG : (selected ? COL_SEL_BG : COL_CARD));
        stroke_round_rect(38, cy, 564, 82, 10, selected ? 2 : 1,
                          done1 ? COL_OK_BD : (selected ? COL_ACCENT : COL_LINE));

        if (selected)
            fill_round_rect(44, cy + 10, 4, 62, 2, COL_ACCENT);

        if (done1) {
            draw_circle(68, cy + 41, 13, COL_OK_FG);
            draw_line_thick(62, cy + 41, 66, cy + 46, 2, COL_OUTER);
            draw_line_thick(66, cy + 46, 75, cy + 36, 2, COL_OUTER);
        } else if (i == 2) {
            draw_circle(68, cy + 41, 13, selected ? COL_WARN_FG : COL_WARN_BG);
            draw_text_centered(g_face_semi, 12, 68, cy + 45,
                               selected ? COL_OUTER : COL_WARN_FG, "R");
        } else {
            draw_circle(68, cy + 41, 13, selected ? COL_ACCENT : COL_BADGE_BG);
            char num[2] = { (char)('1' + i), '\0' };
            draw_text_centered(g_face_semi, 12, 68, cy + 45,
                               selected ? COL_WHITE : COL_MUTED, num);
        }

        draw_text(g_face_semi, 15, 96, cy + 34, done1 ? COL_OK_FG : COL_TEXT, titles[i]);
        int tw = measure_text(g_face_semi, 15, titles[i]);
        char step2_badge[48];
        if (i == 1) {
            snprintf(step2_badge, sizeof(step2_badge), "DEX %s \xc2\xb7 %s",
                     mecha_region_name(g_region), logo_mode_badge_label());
        }
        const char *badge_txt = done1 ? "Completed" : (i == 1 ? step2_badge : badges[i]);
        uint32_t bbg = done1 ? COL_CARD : ((i == 2) ? COL_WARN_BG : ((i == 1) ? COL_OK_BG : COL_BLUE_BG));
        uint32_t bfg = done1 ? COL_OK_FG : ((i == 2) ? COL_WARN_FG : ((i == 1) ? COL_OK_FG : COL_BLUE_FG));
        draw_pill(96 + tw + 12, cy + 18, 19, bbg, bfg, badge_txt);

        draw_text(g_face_med, 11, 96, cy + 58, COL_MUTED, descs[i]);

        if (selected)
            draw_text(g_face_semi, 16, 578, cy + 46, COL_ACCENT, ">");
    }

    draw_footer_menu();
}

static void draw_confirm_modal(void) {
    draw_menu_screen();
    fill_rect_alpha(18, 12, 604, 422, C_HEX(0x000000), 145);

    fill_round_rect(76, 112, 488, 224, 12, COL_SHADOW);
    fill_round_rect(76, 110, 488, 224, 12, COL_CARD);
    stroke_round_rect(76, 110, 488, 224, 12, 1, COL_LINE);

    char l1[128] = "", l2[128] = "", l3[128] = "";

    if (g_pending_act == ACT_UNLOCK) {
        draw_text(g_face_disp, 16, 102, 144, COL_TEXT, "STEP 1: FULL BACKUP + UNLOCK");
        snprintf(l2, sizeof(l2), "Saves 1024-B %s & unlocks WriteNVM.", g_st.default_backup_name);
        snprintf(l3, sizeof(l3), "After completion: UNPLUG AC POWER (COLD), then run Step 2.");
    } else if (g_pending_act == ACT_INSTALL) {
        int is_mc0 = (g_logo_mode == LOGO_MODE_MC0_BOOT && g_st.supported == 4);
        int is_clean = (g_logo_mode == LOGO_MODE_CLEAN && g_st.supported >= 1 && g_st.supported <= 3);
        const char *lmode = is_clean ? "OFF Clean (Experimental)" :
                            (g_logo_mode == LOGO_MODE_SKIP ? "ON" : "OFF (Stock)");
        draw_text(g_face_disp, 16, 102, 144, COL_TEXT, "STEP 2: INSTALL FORCE UNLOCK V3");
        if (is_mc0) {
            snprintf(l1, sizeof(l1), "Retail-DEX (%s)  |  MC0 Boot: mc0:FU3.ELF (Exp)",
                     mecha_region_name(g_region));
            snprintf(l2, sizeof(l2), "Writes DEX/region + 384 B MC0 Boot NVM (DVD-Video OK).");
        } else {
            snprintf(l1, sizeof(l1), "Retail-DEX (%s)  |  Skip Logo: %s",
                     mecha_region_name(g_region), lmode);
            snprintf(l2, sizeof(l2), is_clean ?
                     "Writes DEX/region + 448 B Clean Logo NVM." :
                     "Writes DEX/region + 384 B Force Unlock NVM.");
        }
        if (g_st.state != MC_STATE_UNLOCKED)
            snprintf(l3, sizeof(l3), "Requires Step 1 (Unlock) + COLD power cycle first!");
    } else {
        draw_text(g_face_disp, 16, 102, 144, COL_TEXT, "CONFIRM FULL ORIGINAL NVM RESTORE");
        snprintf(l1, sizeof(l1), "Source: %s%s (1024 B)",
                 g_st.usb_root, g_st.has_backup ? g_st.backup_name : "MISSING");
        snprintf(l2, sizeof(l2), "Restores original CEX/region (192..236) & 256..511.");
        if (g_st.state != MC_STATE_UNLOCKED)
            snprintf(l3, sizeof(l3), "If WriteNVM is locked, run Step 1 + COLD power cycle first.");
    }

    int ly = 176;
    if (l1[0]) { draw_text(g_face_med,  11, 102, ly, COL_TEXT,    l1); ly += 28; }
    if (l2[0]) { draw_text(g_face_semi, 11, 102, ly, COL_ACCENT,  l2); ly += 28; }
    if (l3[0]) { draw_text(g_face_med,  11, 102, ly, COL_CRIT_FG, l3); }

    draw_btn_icon(102, 286, 'X');
    draw_text(g_face_semi, 12, 126, 299, COL_ACCENT, "Confirm & Proceed");
    draw_btn_icon(346, 286, 'O');
    draw_text(g_face_semi, 12, 370, 299, COL_TEXT, "Cancel");
}

static void draw_progress_screen(void) {
    draw_shell_frame();

    fill_round_rect(64, 124, 512, 204, 12, COL_SHADOW);
    fill_round_rect(64, 122, 512, 204, 12, COL_CARD);
    stroke_round_rect(64, 122, 512, 204, 12, 1, COL_LINE);

    draw_text(g_face_disp, 17, 94, 162, COL_TEXT, g_prog_title);
    draw_text(g_face_med, 11, 94, 192, COL_MUTED, g_prog_step);

    int bar_x = 94, bar_y = 218, bar_w = 452, bar_h = 20;
    fill_round_rect(bar_x, bar_y, bar_w, bar_h, 10, COL_BADGE_BG);
    int fill_w = (g_prog_pct * bar_w) / 100;
    if (fill_w > 0) {
        if (fill_w < 20) fill_w = 20;
        if (fill_w > bar_w) fill_w = bar_w;
        fill_round_rect(bar_x, bar_y, fill_w, bar_h, 10, COL_ACCENT);
    }

    char pct_buf[16];
    snprintf(pct_buf, sizeof(pct_buf), "%d%%", g_prog_pct);
    draw_text_centered(g_face_mono, 13, 320, 266, COL_TEXT, pct_buf);
    draw_text_centered(g_face_med, 10, 320, 296, COL_CRIT_FG,
                       "Do NOT remove the USB drive or power off the console!");
}

static void draw_result_screen(void) {
    draw_shell_frame();

    fill_round_rect(54, 114, 532, 232, 12, COL_SHADOW);
    fill_round_rect(54, 112, 532, 232, 12, COL_CARD);
    stroke_round_rect(54, 112, 532, 232, 12, 1, COL_LINE);

    uint32_t c_bg = g_res_ok ? COL_OK_BG : COL_CRIT_BG;
    uint32_t c_fg = g_res_ok ? COL_OK_FG : COL_CRIT_FG;
    draw_circle(320, 158, 22, c_bg);
    if (g_res_ok) {
        draw_line_thick(311, 159, 317, 166, 3, c_fg);
        draw_line_thick(317, 166, 330, 150, 3, c_fg);
    } else {
        draw_line_thick(312, 150, 328, 166, 3, c_fg);
        draw_line_thick(328, 150, 312, 166, 3, c_fg);
    }

    draw_text_centered(g_face_disp, 17, 320, 206, COL_TEXT, g_res_title);
    draw_text_centered(g_face_med, 11, 320, 240, COL_MUTED, g_res_line1);
    draw_text_centered(g_face_semi, 11, 320, 268, c_fg, g_res_line2);

    draw_btn_icon(246, 404, 'O');
    draw_text(g_face_semi, 11, 270, 417, COL_TEXT, "Return to Main Menu");
}

static void redraw_now(void) {
    if (g_screen == SCR_MENU) draw_menu_screen();
    else if (g_screen == SCR_CONFIRM) draw_confirm_modal();
    else if (g_screen == SCR_PROGRESS) draw_progress_screen();
    else draw_result_screen();

    SyncDCache(g_fb, (u8 *)g_fb + FB_W * FB_H * sizeof(u32));
    gsKit_texture_upload(g_gs, &g_tex);
    gsKit_prim_sprite_texture(g_gs, &g_tex,
                              0.0f, 0.0f, 0.0f, 0.0f,
                              (float)g_gs->Width, (float)g_gs->Height,
                              (float)FB_W, (float)FB_H,
                              1, GS_SETREG_RGBAQ(0x80, 0x80, 0x80, 0x80, 0x00));
    gsKit_queue_exec(g_gs);
    gsKit_sync_flip(g_gs);
}

static void on_progress(int pct, const char *step) {
    g_prog_pct = pct;
    snprintf(g_prog_step, sizeof(g_prog_step), "%s", step ? step : "");
    redraw_now();
}

static void run_action(action_t act) {
    g_screen = SCR_PROGRESS;
    g_prog_pct = 0;
    if (act == ACT_UNLOCK) snprintf(g_prog_title, sizeof(g_prog_title), "STEP 1: BACKUP & UNLOCK");
    else if (act == ACT_INSTALL) snprintf(g_prog_title, sizeof(g_prog_title), "STEP 2: INSTALLING FORCE UNLOCK V3");
    else snprintf(g_prog_title, sizeof(g_prog_title), "RESTORING ORIGINAL NVM");
    snprintf(g_prog_step, sizeof(g_prog_step), "Starting...");
    redraw_now();

    if (act == ACT_UNLOCK) {
        g_res_ok = mecha_step1_backup_unlock(&g_st, on_progress,
                                             g_res_line1, sizeof(g_res_line1),
                                             g_res_line2, sizeof(g_res_line2));
        snprintf(g_res_title, sizeof(g_res_title),
                 g_res_ok ? "STEP 1 COMPLETE - UNPLUG AC POWER" : "STEP 1 FAILED");
    } else if (act == ACT_INSTALL) {
        g_res_ok = mecha_step2_install(&g_st, g_logo_mode, g_region, on_progress,
                                       g_res_line1, sizeof(g_res_line1),
                                       g_res_line2, sizeof(g_res_line2));
        snprintf(g_res_title, sizeof(g_res_title),
                 g_res_ok ? "FORCE UNLOCK V3 INSTALLED!" : "INSTALLATION FAILED");
    } else {
        g_res_ok = mecha_step3_restore(&g_st, on_progress,
                                       g_res_line1, sizeof(g_res_line1),
                                       g_res_line2, sizeof(g_res_line2));
        snprintf(g_res_title, sizeof(g_res_title),
                 g_res_ok ? "ORIGINAL NVM RESTORED!" : "RESTORE FAILED");
    }

    g_screen = SCR_RESULT;
    redraw_now();
}

int ui_init(void) {
    g_fb = (u32 *)memalign(64, FB_W * FB_H * sizeof(u32));
    if (!g_fb) return -1;

    if (FT_Init_FreeType(&g_ft) != 0) return -1;
    if (FT_New_Memory_Face(g_ft, font_disp, (FT_Long)size_font_disp, 0, &g_face_disp) != 0) return -1;
    if (FT_New_Memory_Face(g_ft, font_med,  (FT_Long)size_font_med,  0, &g_face_med)  != 0) return -1;
    if (FT_New_Memory_Face(g_ft, font_semi, (FT_Long)size_font_semi, 0, &g_face_semi) != 0) return -1;
    if (FT_New_Memory_Face(g_ft, font_mono, (FT_Long)size_font_mono, 0, &g_face_mono) != 0) return -1;

    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    g_gs = gsKit_init_global();
    g_gs->Mode = gsKit_check_rom();
    g_gs->Interlace = GS_INTERLACED;
    g_gs->Field = GS_FIELD;
    g_gs->Width = 640;
    g_gs->Height = (g_gs->Mode == GS_MODE_PAL) ? 512 : 448;
    g_gs->PSM = GS_PSM_CT24;
    g_gs->PSMZ = GS_PSMZ_16S;
    g_gs->ZBuffering = GS_SETTING_OFF;
    g_gs->DoubleBuffering = GS_SETTING_OFF;
    g_gs->PrimAlphaEnable = GS_SETTING_OFF;
    gsKit_init_screen(g_gs);
    gsKit_mode_switch(g_gs, GS_ONESHOT);

    memset(&g_tex, 0, sizeof(g_tex));
    g_tex.Width = FB_W;
    g_tex.Height = FB_H;
    g_tex.PSM = GS_PSM_CT32;
    g_tex.Filter = GS_FILTER_NEAREST;
    g_tex.Mem = g_fb;
    g_tex.Vram = gsKit_vram_alloc(g_gs, gsKit_texture_size(FB_W, FB_H, GS_PSM_CT32),
                                  GSKIT_ALLOC_USERBUFFER);

    mecha_refresh_status(&g_st);
    if (g_st.state == MC_STATE_UNLOCKED && g_sel == 0) g_sel = 1;
    redraw_now();
    return 0;
}

void ui_run(void) {
    int usb_poll = 0;
    while (1) {
        int btn = ReadCombinedPadStatus();

        if (g_screen == SCR_MENU) {
            if (!btn && !g_st.usb_ok) {
                if (++usb_poll >= 60) {
                    usb_poll = 0;
                    mecha_refresh_status(&g_st);
                    if (g_st.state == MC_STATE_UNLOCKED && g_sel == 0) g_sel = 1;
                    if (g_st.usb_ok) redraw_now();
                }
            } else {
                usb_poll = 0;
            }
            if (btn & PAD_UP) {
                g_sel = (g_sel + 2) % 3;
                if (g_st.state == MC_STATE_UNLOCKED && g_sel == 0) g_sel = 2;
                redraw_now();
            } else if (btn & PAD_DOWN) {
                g_sel = (g_sel + 1) % 3;
                if (g_st.state == MC_STATE_UNLOCKED && g_sel == 0) g_sel = 1;
                redraw_now();
            } else if (btn & PAD_SQUARE) {
                if (g_st.supported == 4) {
                    if (g_logo_mode == LOGO_MODE_SKIP)       g_logo_mode = LOGO_MODE_STOCK;
                    else if (g_logo_mode == LOGO_MODE_STOCK) g_logo_mode = LOGO_MODE_MC0_BOOT;
                    else                                     g_logo_mode = LOGO_MODE_SKIP;
                } else {
                    int max_modes = (g_st.supported >= 1 && g_st.supported <= 3) ? 3 : 2;
                    g_logo_mode = (logo_mode_t)(((int)g_logo_mode + 1) % max_modes);
                }
                redraw_now();
            } else if (btn & PAD_TRIANGLE) {
                g_region = (g_region + 1) % MC_REGION_COUNT;
                redraw_now();
            } else if (btn & PAD_START) {
                mecha_refresh_status(&g_st);
                if (g_st.state == MC_STATE_UNLOCKED && g_sel == 0) g_sel = 1;
                redraw_now();
            } else if (btn & PAD_CIRCLE) {
                break;
            } else if (btn & PAD_CROSS) {
                mecha_refresh_status(&g_st);
                if (g_st.state == MC_STATE_UNLOCKED && g_sel == 0) {
                    g_sel = 1;
                    redraw_now();
                    continue;
                }
                if (!g_st.supported) {
                    g_screen = SCR_RESULT;
                    g_res_ok = 0;
                    snprintf(g_res_title, sizeof(g_res_title), "UNSUPPORTED MECHACON VERSION");
                    snprintf(g_res_line1, sizeof(g_res_line1),
                             "Detected: %02x.%02x (%s)", g_st.ver_hi, g_st.ver_lo,
                             g_st.date_str[0] ? g_st.date_str : "unknown");
                    snprintf(g_res_line2, sizeof(g_res_line2),
                             "Supports MechaCon 5.00-5.12 (5000x), 6.00-6.04 (7000x), 6.06 (7500x), 6.10 (7700x) & 6.12 (9000x).");
                    redraw_now();
                } else if (!g_st.usb_ok) {
                    g_screen = SCR_RESULT;
                    g_res_ok = 0;
                    snprintf(g_res_title, sizeof(g_res_title), "USB DRIVE REQUIRED");
                    snprintf(g_res_line1, sizeof(g_res_line1),
                             "No writable FAT32 USB drive detected (mass0:/ or mass:/).");
                    snprintf(g_res_line2, sizeof(g_res_line2),
                             "Insert a FAT32 USB drive and press Start to refresh.");
                    redraw_now();
                } else {
                    g_pending_act = (action_t)g_sel;
                    g_screen = SCR_CONFIRM;
                    redraw_now();
                }
            }
        } else if (g_screen == SCR_CONFIRM) {
            if (btn & PAD_CROSS) {
                run_action(g_pending_act);
            } else if (btn & PAD_CIRCLE) {
                g_screen = SCR_MENU;
                redraw_now();
            }
        } else if (g_screen == SCR_RESULT) {
            if (btn & (PAD_CIRCLE | PAD_CROSS)) {
                g_screen = SCR_MENU;
                mecha_refresh_status(&g_st);
                if (g_st.state == MC_STATE_UNLOCKED && g_sel == 0) g_sel = 1;
                redraw_now();
            }
        }

        gsKit_vsync_wait();
    }
}

void ui_shutdown(void) {
    if (g_face_disp) FT_Done_Face(g_face_disp);
    if (g_face_med) FT_Done_Face(g_face_med);
    if (g_face_semi) FT_Done_Face(g_face_semi);
    if (g_face_mono) FT_Done_Face(g_face_mono);
    if (g_ft) FT_Done_FreeType(g_ft);
    free(g_fb);
    g_fb = NULL;
}
