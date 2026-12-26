#include "los.h"

static const char *font[] = {
    "  ..... ..... ..... ..... ..... ..... .....",
    "A .###. #...# #...# ##### #...# #...# #...#",
    "B ####. #...# #...# ####. #...# #...# ####.",
    "C .###. #...# #.... #.... #.... #...# .###.",
    "D ####. #...# #...# #...# #...# #...# ####.",
    "E ##### #.... #.... ####. #.... #.... #####",
    "F ##### #.... #.... ####. #.... #.... #....",
    "G .###. #...# #.... #.### #...# #...# .###.",
    "H #...# #...# #...# ##### #...# #...# #...#",
    "I .###. ..#.. ..#.. ..#.. ..#.. ..#.. .###.",
    "J ..### ...#. ...#. ...#. ...#. #..#. .##..",
    "K #...# #..#. #.#.. ##... #.#.. #..#. #...#",
    "L #.... #.... #.... #.... #.... #.... #####",
    "M #...# ##.## #.#.# #...# #...# #...# #...#",
    "N #...# ##..# #.#.# #..## #...# #...# #...#",
    "O .###. #...# #...# #...# #...# #...# .###.",
    "P ####. #...# #...# ####. #.... #.... #....",
    "Q .###. #...# #...# #...# #.#.# #..#. .##.#",
    "R ####. #...# #...# ####. #.#.. #..#. #...#",
    "S .#### #.... #.... .###. ....# ....# ####.",
    "T ##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#..",
    "U #...# #...# #...# #...# #...# #...# .###.",
    "V #...# #...# #...# #...# #...# .#.#. ..#..",
    "W #...# #...# #...# #.#.# #.#.# ##.## #...#",
    "X #...# #...# .#.#. ..#.. .#.#. #...# #...#",
    "Y #...# #...# .#.#. ..#.. ..#.. ..#.. ..#..",
    "Z ##### ....# ...#. ..#.. .#... #.... #####",
    "a ..... ..... .###. ....# .#### #...# .####",
    "b #.... #.... ####. #...# #...# #...# ####.",
    "c ..... ..... .###. #.... #.... #...# .###.",
    "d ....# ....# .#### #...# #...# #...# .####",
    "e ..... ..... .###. #...# ##### #.... .###.",
    "f ..##. .#... ###.. .#... .#... .#... .#...",
    "g ..... .#### #...# #...# .#### ....# .###.",
    "h #.... #.... ####. #...# #...# #...# #...#",
    "i ..#.. ..... .##.. ..#.. ..#.. ..#.. .###.",
    "j ...#. ..... ..##. ...#. ...#. #..#. .##..",
    "k #.... #.... #..#. #.#.. ##... #.#.. #..#.",
    "l .##.. ..#.. ..#.. ..#.. ..#.. ..#.. .###.",
    "m ..... ..... ##.#. #.#.# #.#.# #...# #...#",
    "n ..... ..... ####. #...# #...# #...# #...#",
    "o ..... ..... .###. #...# #...# #...# .###.",
    "p ..... ####. #...# #...# ####. #.... #....",
    "q ..... .#### #...# #...# .#### ....# ....#",
    "r ..... ..... #.##. ##..# #.... #.... #....",
    "s ..... ..... .#### #.... .###. ....# ####.",
    "t .#... .#... ###.. .#... .#... .#..# ..##.",
    "u ..... ..... #...# #...# #...# #...# .####",
    "v ..... ..... #...# #...# #...# .#.#. ..#..",
    "w ..... ..... #...# #...# #.#.# #.#.# .#.#.",
    "x ..... ..... #...# .#.#. ..#.. .#.#. #...#",
    "y ..... #...# #...# #...# .#### ....# .###.",
    "z ..... ..... ##### ...#. ..#.. .#... #####",
    "0 .###. #...# #..## #.#.# ##..# #...# .###.",
    "1 ..#.. .##.. ..#.. ..#.. ..#.. ..#.. .###.",
    "2 .###. #...# ....# ...#. ..#.. .#... #####",
    "3 ##### ...#. ..#.. ...#. ....# #...# .###.",
    "4 ...#. ..##. .#.#. #..#. ##### ...#. ...#.",
    "5 ##### #.... ####. ....# ....# #...# .###.",
    "6 ..##. .#... #.... ####. #...# #...# .###.",
    "7 ##### ....# ...#. ..#.. .#... .#... .#...",
    "8 .###. #...# #...# .###. #...# #...# .###.",
    "9 .###. #...# #...# .#### ....# ...#. .##..",
    ". ..... ..... ..... ..... ..... .##.. .##..",
    ", ..... ..... ..... ..... .##.. .##.. .#...",
    ": ..... .##.. .##.. ..... .##.. .##.. .....",
    "; ..... .##.. .##.. ..... .##.. .##.. .#...",
    "! ..#.. ..#.. ..#.. ..#.. ..#.. ..... ..#..",
    "? .###. #...# ....# ...#. ..#.. ..... ..#..",
    "- ..... ..... ..... ##### ..... ..... .....",
    "/ ....# ....# ...#. ..#.. .#... #.... #....",
    "> #.... .#... ..#.. ...#. ..#.. .#... #....",
    "< ....# ...#. ..#.. .#... ..#.. ...#. ....#",
    "= ..... ..... ##### ..... ##### ..... .....",
    "_ ..... ..... ..... ..... ..... ..... #####",
    "( ...#. ..#.. .#... .#... .#... ..#.. ...#.",
    ") .#... ..#.. ...#. ...#. ...#. ..#.. .#...",
    "+ ..... ..#.. ..#.. ##### ..#.. ..#.. .....",
    "* ..... ..#.. #.#.# .###. #.#.# ..#.. .....",
    "% ##..# ##..# ...#. ..#.. .#... #..## #..##",
    "# .#.#. .#.#. ##### .#.#. ##### .#.#. .#.#.",
    "@ .###. #...# #.### #.#.# #.### #.... .###.",
    "[ .###. .#... .#... .#... .#... .#... .###.",
    "] .###. ...#. ...#. ...#. ...#. ...#. .###.",
    "{ ..##. .#... .#... #.... .#... .#... ..##.",
    "} .##.. ...#. ...#. ....# ...#. ...#. .##..",
    "' ..#.. ..#.. ..... ..... ..... ..... .....",
    "\" .#.#. .#.#. ..... ..... ..... ..... .....",
    "$ ..#.. .#### #.#.. .###. ..#.# ####. ..#..",
    "& .##.. #..#. #.#.. .#... #.#.# #..#. .##.#",
    "| ..#.. ..#.. ..#.. ..#.. ..#.. ..#.. ..#..",
    "^ ..#.. .#.#. #...# ..... ..... ..... .....",
    "~ ..... ..... .#... #.#.# ...#. ..... .....",
    "\\ #.... #.... .#... ..#.. ...#. ....# ....#",
};
#define NGLYPH (sizeof(font)/sizeof(font[0]))

static int cur_col = 0, cur_row = 1, esc = 0, esc_num = 0;
static int cursor_on = 0;

void fb_init(void) {
    LCD_TIM0 = 0x3F1F3F9C; LCD_TIM1 = 0x090B61DF; LCD_TIM2 = 0x067F1800;
    LCD_UPBASE = FB_ADDR;
    /* 0x929 = LCDEN | 16bpp TFT | BGR: gives standard RGB565 on QEMU
     * VersatilePB (red = bits 15..11).  0x829 (as in 4.1) swaps red
     * and blue channels on this board. */
    LCD_CTRL = 0x929;
}
void fb_clear(unsigned color) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    for (int i = 0; i < FB_W * FB_H; i++) fb[i] = (unsigned short)color;
}
void fb_clear_console(void) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    for (int i = FB_W * CH; i < FB_W * FB_H; i++) fb[i] = 0;
}
void fb_rect(int x, int y, int w, int h, unsigned color) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    for (int j = y; j < y + h; j++) {
        if (j < 0 || j >= FB_H) continue;
        for (int i = x; i < x + w; i++) {
            if (i < 0 || i >= FB_W) continue;
            fb[j * FB_W + i] = (unsigned short)color;
        }
    }
}
/* Copy a rectangle from user memory into the framebuffer. */
void fb_blit(int x, int y, int w, int h, const unsigned short *src) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < 0 || yy >= FB_H) continue;
        for (int i = 0; i < w; i++) {
            int xx = x + i;
            if (xx < 0 || xx >= FB_W) continue;
            fb[yy * FB_W + xx] = src[j * w + i];
        }
    }
}
/* Copy a rectangle from the framebuffer into user memory. */
void fb_grab(int x, int y, int w, int h, unsigned short *dst) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        for (int i = 0; i < w; i++) {
            int xx = x + i;
            dst[j * w + i] = (yy >= 0 && yy < FB_H && xx >= 0 && xx < FB_W)
                             ? fb[yy * FB_W + xx] : 0;
        }
    }
}
static void fb_scroll(void) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    int start = FB_W * CH, total = FB_W * FB_H, shift = FB_W * CH;
    for (int i = start; i < total - shift; i++) fb[i] = fb[i + shift];
    for (int i = total - shift; i < total; i++) fb[i] = 0;
}
void scr_home(void) { cur_col = 0; cur_row = 1; }

static void draw_cursor_bar(void) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    int x0 = cur_col * CW, y0 = cur_row * CH;
    for (int y = y0 + 12; y < y0 + 14; y++)
        for (int x = x0; x < x0 + 10; x++)
            if (x >= 0 && x < FB_W && y >= 0 && y < FB_H) fb[y * FB_W + x] = 0x7BEF;
}
/* Show/hide the text cursor.  Hiding never paints over user graphics. */
void scr_cursor(int on) {
    cursor_on = on;
    if (on) draw_cursor_bar();
}
static const char *find_glyph(char c) {
    for (unsigned i = 0; i < NGLYPH; i++)
        if (font[i][0] == c) return font[i];
    return font[0];
}
void scr_glyph_c(int col, int row, char c, unsigned short fg, unsigned short bg) {
    const char *g = find_glyph(c);
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    int x0 = col * CW, y0 = row * CH;
    /* fill the whole cell with the background first: the 5x7 glyph does not
     * cover the full 12x16 cell, so coloured backgrounds need this. */
    for (int y = y0; y < y0 + CH; y++) {
        if (y < 0 || y >= FB_H) continue;
        for (int x = x0; x < x0 + CW; x++)
            if (x >= 0 && x < FB_W) fb[y * FB_W + x] = bg;
    }
    for (int r = 0; r < 7; r++)
        for (int k = 0; k < 5; k++)
            if (g[2 + r * 6 + k] == '#')
                for (int dy = 0; dy < SC; dy++)
                    for (int dx = 0; dx < SC; dx++) {
                        int x = x0 + k * SC + dx, y = y0 + r * SC + dy;
                        if (x >= 0 && x < FB_W && y >= 0 && y < FB_H) fb[y * FB_W + x] = fg;
                    }
}
static void scr_glyph(int col, int row, char c) { scr_glyph_c(col, row, c, 0xFFFF, 0x0000); }

/* Draw text at a pixel position with an arbitrary integer scale.
 * If bit 31 of bg is set, background pixels are left untouched.            */
void scr_text_px(int x, int y, int scale, const char *s, unsigned fg, unsigned bg) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    if (scale < 1) scale = 1;
    int transparent = (bg & 0x80000000u) != 0;
    unsigned short f = (unsigned short)fg, b = (unsigned short)bg;
    for (; *s; s++) {
        const char *g = find_glyph(*s);
        for (int r = 0; r < 7; r++)
            for (int k = 0; k < 5; k++) {
                int on = (g[2 + r * 6 + k] == '#');
                if (!on && transparent) continue;
                unsigned short v = on ? f : b;
                int px = x + k * scale, py = y + r * scale;
                for (int dy = 0; dy < scale; dy++)
                    for (int dx = 0; dx < scale; dx++) {
                        int xx = px + dx, yy = py + dy;
                        if (xx >= 0 && xx < FB_W && yy >= 0 && yy < FB_H) fb[yy * FB_W + xx] = v;
                    }
            }
        x += 6 * scale;
    }
}

static void scr_putc_raw(char c) {
    if (esc) {
        if (c >= '0' && c <= '9') { esc_num = esc_num * 10 + (c - '0'); return; }
        if (c == '[') { esc_num = 0; return; }
        if (c >= '@' && c <= '~') {
            int n = esc_num ? esc_num : 1;
            if (c == 'J') { fb_clear_console(); scr_home(); }
            else if (c == 'C') { cur_col += n; if (cur_col >= COLS) cur_col = COLS - 1; }
            else if (c == 'D') { cur_col -= n; if (cur_col < 0) cur_col = 0; }
            esc = 0; esc_num = 0;
        }
        return;
    }
    if (c == 27) { esc = 1; esc_num = 0; return; }
    if (c == '\r') { cur_col = 0; return; }
    if (c == '\n') { cur_row++; cur_col = 0; }
    else if (c == '\b') { if (cur_col) cur_col--; scr_glyph(cur_col, cur_row, ' '); }
    else { scr_glyph(cur_col, cur_row, c); cur_col++; }
    if (cur_col >= COLS) { cur_col = 0; cur_row++; }
    while (cur_row >= ROWS) { fb_scroll(); cur_row--; }
}
void scr_putc(char c) { scr_putc_raw(c); if (cursor_on) draw_cursor_bar(); }
