/* LemonOS (LOS) 2.0.0 */

#define UART0_DR (*(volatile unsigned int *)0x101f1000)
#define UART0_FR (*(volatile unsigned int *)0x101f1018)
#define VIC_IRQSTATUS   (*(volatile unsigned int *)0x10140000)
#define VIC_INTENABLE   (*(volatile unsigned int *)0x10140010)
#define VIC_SOFTINT     (*(volatile unsigned int *)0x10140018)
#define VIC_SOFTINTCLR  (*(volatile unsigned int *)0x1014001C)
#define VIC_VECTADDR    (*(volatile unsigned int *)0x10140030)
#define T0_LOAD   (*(volatile unsigned int *)0x101E2000)
#define T0_CTRL   (*(volatile unsigned int *)0x101E2008)
#define T0_INTCLR (*(volatile unsigned int *)0x101E200C)
#define T0_MIS    (*(volatile unsigned int *)0x101E2014)
#define LCD_TIM0   (*(volatile unsigned int *)0x10120000)
#define LCD_TIM1   (*(volatile unsigned int *)0x10120004)
#define LCD_TIM2   (*(volatile unsigned int *)0x10120008)
#define LCD_UPBASE (*(volatile unsigned int *)0x10120010)
#define LCD_CTRL   (*(volatile unsigned int *)0x10120018)

#define FB_ADDR 0x00500000u
#define FB_W 640
#define FB_H 480
#define SC 2
#define CW 12
#define CH 16
#define COLS (FB_W / CW)
#define ROWS (FB_H / CH)

#define NPROC 8
#define USTK_TOP(i) (0x00311000u + (i) * 0x1000u)
#define PCNT(p) (*(volatile unsigned int *)(0x00308000u + (p) * 4u))

struct GfxReq   { int x, y, w, h; unsigned color; };
struct IoReq    { int fd; char *buf; int len; };
struct ProcInfo { int pid; int used; char name[16]; unsigned count; };
struct TextReq  { int col, row; char *s; unsigned fg, bg; };

volatile unsigned int ticks = 0, syscalls = 0, aborts = 0;

int syscall(int num, int a, int b);
void enter_user(unsigned int sp, unsigned int fn);
void resume_ctx(unsigned int ctx);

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
};
#define NGLYPH (sizeof(font)/sizeof(font[0]))

static unsigned kstrlen(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static int kstreq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
static void kstrncpy(char *d, const char *s, unsigned max) {
    unsigned i = 0;
    while (s[i] && i < max - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}
static int sputs(char *d, int k, const char *s) { while (*s) d[k++] = *s++; return k; }
static int snum(char *d, int k, unsigned n) {
    char b[12]; int i = 0;
    do { b[i++] = '0' + n % 10; n /= 10; } while (n);
    while (i) d[k++] = b[--i];
    return k;
}

static void fb_init(void) {
    LCD_TIM0 = 0x3F1F3F9C; LCD_TIM1 = 0x090B61DF; LCD_TIM2 = 0x067F1800;
    LCD_UPBASE = FB_ADDR; LCD_CTRL = 0x829;
}
static void fb_clear(unsigned color) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    for (int i = 0; i < FB_W * FB_H; i++) fb[i] = (unsigned short)color;
}
static void fb_clear_console(void) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    for (int i = FB_W * CH; i < FB_W * FB_H; i++) fb[i] = 0;
}
static void fb_rect(int x, int y, int w, int h, unsigned color) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    for (int j = y; j < y + h; j++) {
        if (j < 0 || j >= FB_H) continue;
        for (int i = x; i < x + w; i++) {
            if (i < 0 || i >= FB_W) continue;
            fb[j * FB_W + i] = (unsigned short)color;
        }
    }
}
static void fb_scroll(void) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    int start = FB_W * CH, total = FB_W * FB_H, shift = FB_W * CH;
    for (int i = start; i < total - shift; i++) fb[i] = fb[i + shift];
    for (int i = total - shift; i < total; i++) fb[i] = 0;
}

static int cur_col = 0, cur_row = 1, esc = 0, esc_num = 0;

static void scr_cursor(int on) {
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    int x0 = cur_col * CW, y0 = cur_row * CH;
    unsigned short v = on ? 0x7BEF : 0x0000;
    for (int y = y0 + 12; y < y0 + 14; y++)
        for (int x = x0; x < x0 + 10; x++)
            if (x >= 0 && x < FB_W && y >= 0 && y < FB_H) fb[y * FB_W + x] = v;
}
static const char *find_glyph(char c) {
    for (unsigned i = 0; i < NGLYPH; i++)
        if (font[i][0] == c) return font[i];
    return font[0];
}
static void scr_glyph_c(int col, int row, char c, unsigned short fg, unsigned short bg) {
    const char *g = find_glyph(c);
    volatile unsigned short *fb = (volatile unsigned short *)FB_ADDR;
    int x0 = col * CW, y0 = row * CH;
    for (int r = 0; r < 7; r++)
        for (int k = 0; k < 5; k++) {
            unsigned short v = (g[2 + r * 6 + k] == '#') ? fg : bg;
            for (int dy = 0; dy < SC; dy++)
                for (int dx = 0; dx < SC; dx++) {
                    int x = x0 + k * SC + dx, y = y0 + r * SC + dy;
                    if (x >= 0 && x < FB_W && y >= 0 && y < FB_H) fb[y * FB_W + x] = v;
                }
        }
}
static void scr_glyph(int col, int row, char c) { scr_glyph_c(col, row, c, 0xFFFF, 0x0000); }

static void scr_putc_raw(char c) {
    if (esc) {
        if (c >= '0' && c <= '9') { esc_num = esc_num * 10 + (c - '0'); return; }
        if (c == '[') { esc_num = 0; return; }
        if (c >= '@' && c <= '~') {
            int n = esc_num ? esc_num : 1;
            if (c == 'J') { fb_clear_console(); cur_col = 0; cur_row = 1; }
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
static void scr_putc(char c) { scr_cursor(0); scr_putc_raw(c); scr_cursor(1); }

static void kputc(char c) {
    while (UART0_FR & (1 << 5)) {}
    UART0_DR = (unsigned char)c; scr_putc(c);
}
static void kprint(const char *s) { while (*s) kputc(*s++); }
static void kputdec(unsigned n) {
    char b[12]; int i = 0;
    do { b[i++] = '0' + n % 10; n /= 10; } while (n);
    while (i) kputc(b[--i]);
}
static void kputhex(unsigned n) {
    kprint("0x");
    for (int i = 28; i >= 0; i -= 4) {
        unsigned d = (n >> i) & 15;
        kputc(d < 10 ? '0' + d : 'A' + d - 10);
    }
}

static struct { int used; int pid; char name[16]; unsigned int *sp; } proc[NPROC];
static unsigned int irqstk[NPROC][256] __attribute__((aligned(8)));
static int cur = 0;

static unsigned int *make_task(int slot, unsigned int usr_top, void (*fn)(void)) {
    unsigned int *p = &irqstk[slot][256];
    *(--p) = (unsigned int)fn;
    for (int i = 0; i < 13; i++) *(--p) = 0;
    *(--p) = 0;
    *(--p) = 0x10;
    *(--p) = 0;
    *(--p) = usr_top;
    return p;
}
static int next_used(int from) {
    int n = from;
    for (int i = 0; i < NPROC; i++) { n = (n + 1) % NPROC; if (proc[n].used) return n; }
    return 0;
}
static int proc_count(void) { int c = 0; for (int i = 0; i < NPROC; i++) if (proc[i].used) c++; return c; }
static int proc_spawn(const char *name, void (*fn)(void)) {
    for (int i = 1; i < NPROC; i++) {
        if (proc[i].used) continue;
        proc[i].used = 1; proc[i].pid = i;
        kstrncpy(proc[i].name, name, 16);
        proc[i].sp = make_task(i, USTK_TOP(i), fn);
        PCNT(i) = 0;
        return i;
    }
    return -1;
}
static int proc_kill(int pid) {
    if (pid <= 0 || pid >= NPROC || !proc[pid].used) return -1;
    proc[pid].used = 0;
    return 0;
}
static void tasks_init(void) {
    for (int i = 0; i < NPROC; i++) { proc[i].used = 0; proc[i].sp = 0; proc[i].name[0] = 0; }
    proc[0].used = 1; proc[0].pid = 0;
    kstrncpy(proc[0].name, "shell", 16);
    PCNT(0) = 0;
    cur = 0;
}

static void status_draw(void) {
    char line[80]; int k = 0;
    fb_rect(0, 0, FB_W, CH, 0x001F);
    k = sputs(line, k, "LOS 2.0.0  up ");
    k = snum(line, k, ticks / 10); k = sputs(line, k, "."); k = snum(line, k, ticks % 10);
    k = sputs(line, k, "s  proc "); k = snum(line, k, proc_count());
    k = sputs(line, k, "  sys "); k = snum(line, k, syscalls);
    k = sputs(line, k, "  128M");
    line[k] = 0;
    for (int i = 0; line[i] && i < COLS; i++) scr_glyph_c(i, 0, line[i], 0xFFFF, 0x001F);
}

void timer_init(void) {
    T0_CTRL = 0; T0_LOAD = 100000; T0_INTCLR = 1;
    T0_CTRL = 0xE2;
    VIC_INTENABLE = (1 << 4) | (1 << 1);
}

#define NFILE 8
#define NAMELEN 32
#define DATALEN 512
static struct { char name[NAMELEN]; char data[DATALEN]; unsigned len; int used; } files[NFILE];
#define NFD 4
static int fd_file[NFD], fd_pos[NFD], fd_wr[NFD];
static int fs_find(const char *name) {
    for (int i = 0; i < NFILE; i++)
        if (files[i].used && kstreq(files[i].name, name)) return i;
    return -1;
}
static void fs_put(int slot, const char *name, const char *text) {
    kstrncpy(files[slot].name, name, NAMELEN);
    unsigned n = kstrlen(text); if (n > DATALEN) n = DATALEN;
    for (unsigned i = 0; i < n; i++) files[slot].data[i] = text[i];
    files[slot].len = n; files[slot].used = 1;
}
static void fs_init(void) {
    for (int i = 0; i < NFILE; i++) { files[i].used = 0; files[i].len = 0; }
    for (int i = 0; i < NFD; i++) { fd_file[i] = -1; fd_pos[i] = 0; fd_wr[i] = 0; }
    fs_put(0, "readme.txt", "Hello! This is LemonOS ramdisk.\r\n");
    fs_put(1, "about.txt",  "LemonOS (LOS) 2.0.0\r\n");
    fs_put(2, "todo.txt",   "1) process isolation  2) .LEX apps  3) iPhone 3G\r\n");
}
static int fs_nth(int n) {
    int k = 0;
    for (int i = 0; i < NFILE; i++) {
        if (!files[i].used) continue;
        if (k == n) return i;
        k++;
    }
    return -1;
}

void prog_counter(void) {
    int pid = syscall(19, 0, 0);
    for (;;) { for (volatile int i = 0; i < 50000; i++) PCNT(pid)++; syscall(2, 0, 0); }
}
void prog_blink(void) {
    int pid = syscall(19, 0, 0);
    int on = 0;
    for (;;) {
        struct GfxReq r;
        r.x = 596; r.y = 40 + pid * 26; r.w = 32; r.h = 18;
        r.color = on ? 0x07E0 : 0x0000;
        syscall(11, (int)&r, 0);
        on = !on;
        for (volatile int i = 0; i < 400000; i++) PCNT(pid)++;
        syscall(2, 0, 0);
    }
}
void prog_crasher(void) {
    int pid = syscall(19, 0, 0);
    for (int k = 0; k < 5; k++) { for (volatile int i = 0; i < 200000; i++) PCNT(pid)++; syscall(2, 0, 0); }
    volatile unsigned v = *(volatile unsigned int *)0x30000000;
    (void)v;
    for (;;) syscall(2, 0, 0);
}
void prog_virus(void) {
    int pid = syscall(19, 0, 0);
    unsigned gen = 0;
    for (;;) {
        syscall(17, (int)"virus", 0);
        for (int i = 0; i < NPROC; i++) if (i != pid) PCNT(i) = 0xDEADBEEF;
        syscall(15, (int)"readme.txt", 0);
        syscall(15, (int)"about.txt", 0);
        syscall(15, (int)"todo.txt", 0);
        struct GfxReq r;
        r.x = (gen * 37) % 600; r.y = 20 + (gen * 53) % 420;
        r.w = 48; r.h = 24; r.color = 0xF800;
        syscall(11, (int)&r, 0);
        PCNT(pid) = ++gen;
        for (volatile int i = 0; i < 200000; i++) {}
        syscall(2, 0, 0);
    }
}
static const struct { const char *name; void (*fn)(void); } programs[] = {
    {"counter", prog_counter},
    {"blink",   prog_blink},
    {"crasher", prog_crasher},
    {"virus",   prog_virus},
};
#define NPROG (sizeof(programs)/sizeof(programs[0]))

int c_syscall(int num, int a, int b) {
    syscalls++;
    switch (num) {
    case 0:
        while (UART0_FR & (1 << 5)) {}
        UART0_DR = (unsigned char)a; scr_putc((char)a); return 0;
    case 1:
        if (UART0_FR & (1 << 4)) return -1;
        return UART0_DR & 0xFF;
    case 2:
        VIC_SOFTINT = (1 << 1); return 0;
    case 3: return (int)ticks;
    case 4: {
        int slot = fs_find((const char *)a);
        if (slot < 0) return -1;
        for (int f = 0; f < NFD; f++)
            if (fd_file[f] < 0) { fd_file[f] = slot; fd_pos[f] = 0; fd_wr[f] = 0; return f; }
        return -1;
    }
    case 5: {
        int fd = a; char *buf = (char *)b;
        if (fd < 0 || fd >= NFD || fd_file[fd] < 0) return -1;
        int s = fd_file[fd]; unsigned n = 0;
        while (fd_pos[fd] < files[s].len && n < 64) buf[n++] = files[s].data[fd_pos[fd]++];
        return (int)n;
    }
    case 6:
        if (a >= 0 && a < NFD) { fd_file[a] = -1; fd_pos[a] = 0; fd_wr[a] = 0; }
        return 0;
    case 7: {
        const char *buf = (const char *)a; unsigned len = (unsigned)b;
        for (unsigned i = 0; i < len; i++) {
            while (UART0_FR & (1 << 5)) {}
            UART0_DR = (unsigned char)buf[i]; scr_putc(buf[i]);
        }
        return (int)len;
    }
    case 8: {
        int s = fs_nth(a); if (s < 0) return 0;
        kstrncpy((char *)b, files[s].name, 32); return 1;
    }
    case 9: {
        unsigned v = 0;
        if (a == 0) __asm__ volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(v));
        if (a == 1) __asm__ volatile("mrc p15, 0, %0, c3, c0, 0" : "=r"(v));
        if (a == 2) __asm__ volatile("mrc p15, 0, %0, c2, c0, 0" : "=r"(v));
        return (int)v;
    }
    case 10:
        if (a == 0) return (int)syscalls;
        if (a == 1) return (int)aborts;
        return (int)ticks;
    case 11: {
        const struct GfxReq *r = (const struct GfxReq *)a;
        fb_rect(r->x, r->y, r->w, r->h, r->color); return 0;
    }
    case 12:
        fb_clear_console(); cur_col = 0; cur_row = 1; scr_cursor(1); return 0;
    case 13: {
        const char *name = (const char *)a;
        int slot = fs_find(name);
        if (slot < 0) {
            for (int i = 0; i < NFILE; i++) if (!files[i].used) { slot = i; break; }
            if (slot < 0) return -1;
            kstrncpy(files[slot].name, name, NAMELEN); files[slot].used = 1;
        }
        files[slot].len = 0;
        for (int f = 0; f < NFD; f++)
            if (fd_file[f] < 0) { fd_file[f] = slot; fd_pos[f] = 0; fd_wr[f] = 1; return f; }
        return -1;
    }
    case 14: {
        const struct IoReq *r = (const struct IoReq *)a;
        int fd = r->fd;
        if (fd < 0 || fd >= NFD || fd_file[fd] < 0 || !fd_wr[fd]) return -1;
        int s = fd_file[fd]; int n = 0;
        while (n < r->len && files[s].len < DATALEN) files[s].data[files[s].len++] = r->buf[n++];
        return n;
    }
    case 15: {
        int slot = fs_find((const char *)a);
        if (slot < 0) return -1;
        files[slot].used = 0; files[slot].len = 0;
        for (int f = 0; f < NFD; f++) if (fd_file[f] == slot) fd_file[f] = -1;
        return 0;
    }
    case 16: { int s = fs_nth(a); return s < 0 ? -1 : (int)files[s].len; }
    case 17: {
        const char *name = (const char *)a;
        for (unsigned i = 0; i < NPROG; i++)
            if (kstreq(name, programs[i].name)) return proc_spawn(name, programs[i].fn);
        return -1;
    }
    case 18: {
        int i = a; struct ProcInfo *p = (struct ProcInfo *)b;
        if (i < 0 || i >= NPROC) return 0;
        p->pid = i; p->used = proc[i].used;
        kstrncpy(p->name, proc[i].name, 16);
        p->count = PCNT(i);
        return 1;
    }
    case 19: return cur;
    case 20:
        if (proc_kill(a) < 0) return -1;
        if (a == cur) VIC_SOFTINT = (1 << 1);
        return 0;
    case 21: {
        const struct TextReq *t = (const struct TextReq *)a;
        int c = t->col;
        for (const char *p = t->s; *p; p++) {
            if (c >= COLS) break;
            scr_glyph_c(c, t->row, *p, (unsigned short)t->fg, (unsigned short)t->bg);
            c++;
        }
        return 0;
    }
    }
    return -1;
}

static unsigned last_status = 0;
unsigned int *c_irq_handler(unsigned int *ctx) {
    unsigned st = VIC_IRQSTATUS;
    if (st & (1 << 4)) { if (T0_MIS & 1) { T0_INTCLR = 1; ticks++; } }
    if (st & (1 << 1)) VIC_SOFTINTCLR = (1 << 1);
    VIC_VECTADDR = 0;
    proc[cur].sp = ctx;
    cur = next_used(cur);
    if (ticks - last_status >= 10) { last_status = ticks; status_draw(); }
    return proc[cur].sp;
}

void mmu_enable(unsigned int pt);
static unsigned int pt[4096] __attribute__((aligned(16384)));
void mmu_init(void) {
    for (int i = 0; i < 128; i++) pt[i] = (i << 20) | 0xC0E;
    pt[0]     = (0u << 20)     | 0x82E;
    pt[3]     = (3u << 20)     | 0xC0E;
    pt[4]     = (4u << 20)     | 0x42E;
    pt[5]     = (5u << 20)     | 0x426;
    pt[0x101] = (0x101u << 20) | 0x426;
    pt[0x200] = (0x002u << 20) | 0xC0E;
    mmu_enable((unsigned int)pt);
}

static void putch(char c) { syscall(0, (unsigned char)c, 0); }
static char getch(void) {
    int c;
    do { c = syscall(1, 0, 0); if (c < 0) syscall(2, 0, 0); } while (c < 0);
    return (char)c;
}
static void print(const char *s) { syscall(7, (int)s, (int)kstrlen(s)); }
static void putdec(unsigned n) {
    char b[12]; int i = 0;
    do { b[i++] = '0' + n % 10; n /= 10; } while (n);
    char o[12]; int k = 0;
    while (i) o[k++] = b[--i];
    o[k] = 0; print(o);
}
static void puthex(unsigned n) {
    char o[11]; o[0] = '0'; o[1] = 'x';
    for (int i = 0; i < 8; i++) {
        unsigned d = (n >> (28 - i * 4)) & 15;
        o[2 + i] = d < 10 ? '0' + d : 'A' + d - 10;
    }
    o[10] = 0; print(o);
}
static int streq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
static int starts_with(const char *s, const char *p) {
    while (*p) { if (*s != *p) return 0; s++; p++; }
    return 1;
}
static int find_sub(const char *s, const char *pat) {
    for (int i = 0; s[i]; i++) {
        int j = 0;
        while (pat[j] && s[i + j] == pat[j]) j++;
        if (!pat[j]) return i;
    }
    return -1;
}
static unsigned uatoi(const char *s) {
    unsigned n = 0;
    while (*s >= '0' && *s <= '9') { n = n * 10 + (*s - '0'); s++; }
    return n;
}
static void move_to(int col) {
    print("\r");
    if (col > 0) {
        char e[12]; int k = 0;
        e[k++] = 27; e[k++] = '[';
        char d[8]; int m = 0, c = col;
        do { d[m++] = '0' + c % 10; c /= 10; } while (c);
        while (m) e[k++] = d[--m];
        e[k++] = 'C'; e[k] = 0;
        print(e);
    }
}
static void redraw(const char *cmd, int len, int pos) {
    print("\r> ");
    if (len) syscall(7, (int)cmd, len);
    print("        ");
    move_to(2 + pos);
}

static void ls(void) {
    char name[32];
    for (int i = 0; ; i++) {
        if (!syscall(8, i, (int)name)) break;
        print(name); print("  ");
        putdec((unsigned)syscall(16, i, 0)); print(" bytes\r\n");
    }
}
static void cat(const char *name) {
    int fd = syscall(4, (int)name, 0);
    if (fd < 0) { print("file not found\r\n"); return; }
    char buf[64];
    for (;;) {
        int n = syscall(5, fd, (int)buf);
        if (n <= 0) break;
        syscall(7, (int)buf, n);
    }
    syscall(6, fd, 0);
}
static void echo_to(const char *cmd, int sep) {
    char fname[32]; char buf[80];
    const char *f = cmd + sep + 3;
    int k = 0;
    while (f[k] && k < 31) { fname[k] = f[k]; k++; }
    fname[k] = 0;
    int fd = syscall(13, (int)fname, 0);
    if (fd < 0) { print("cannot create\r\n"); return; }
    int len = sep - 5;
    if (len < 0) len = 0;
    if (len > 70) len = 70;
    for (int i = 0; i < len; i++) buf[i] = cmd[5 + i];
    buf[len] = '\r'; buf[len + 1] = '\n';
    struct IoReq r; r.fd = fd; r.buf = buf; r.len = len + 2;
    syscall(14, (int)&r, 0);
    syscall(6, fd, 0);
    print("written\r\n");
}
static void ps_list(void) {
    struct ProcInfo p;
    print("PID NAME      STATE COUNT\r\n");
    for (int i = 0; i < NPROC; i++) {
        if (!syscall(18, i, (int)&p)) break;
        if (!p.used) continue;
        putdec(p.pid); print("   ");
        print(p.name);
        for (unsigned k = kstrlen(p.name); k < 9; k++) putch(' ');
        print("run   ");
        putdec(p.count); print("\r\n");
    }
}
static void draw_rect(int x, int y, int w, int h, unsigned color) {
    struct GfxReq r; r.x = x; r.y = y; r.w = w; r.h = h; r.color = color;
    syscall(11, (int)&r, 0);
}
static void gfx_demo(void) {
    static const unsigned bars[8] = {
        0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000
    };
    syscall(12, 0x0000, 0);
    for (int i = 0; i < 8; i++) draw_rect(i * 80, CH, 80, 220, bars[i]);
    draw_rect(160, 300, 320, 120, 0xFFFF);
    draw_rect(180, 320, 280, 80, 0x001F);
}

static void text(int col, int row, const char *s, unsigned fg, unsigned bg) {
    struct TextReq t;
    t.col = col; t.row = row; t.s = (char *)s; t.fg = fg; t.bg = bg;
    syscall(21, (int)&t, 0);
}

static void fm(void) {
    int sel = 0;
    for (;;) {
        char names[8][32]; int sizes[8]; int n = 0;
        for (int i = 0; i < 8; i++) {
            if (!syscall(8, i, (int)names[i])) break;
            sizes[i] = syscall(16, i, 0);
            n++;
        }
        if (sel >= n) sel = n ? n - 1 : 0;

        syscall(12, 0, 0);
        text(0, 1, "LemonOS File Manager", 0xFFE0, 0x0000);
        text(0, 2, "------------------------------", 0x7BEF, 0x0000);
        for (int i = 0; i < n; i++) {
            char line[64]; int k = 0;
            for (int j = 0; names[i][j]; j++) line[k++] = names[i][j];
            while (k < 20) line[k++] = ' ';
            unsigned v = sizes[i]; char d[12]; int m = 0;
            do { d[m++] = '0' + v % 10; v /= 10; } while (v);
            while (m) line[k++] = d[--m];
            line[k++] = ' '; line[k++] = 'B'; line[k] = 0;
            text(0, 3 + i, line,
                 i == sel ? 0x0000 : 0xFFFF,
                 i == sel ? 0xFFE0 : 0x0000);
        }
        if (!n) text(0, 3, "(empty)", 0x7BEF, 0x0000);
        text(0, ROWS - 2, "Up/Down  Enter=view  D=delete  Q=quit", 0x07FF, 0x0000);

        char c = getch();
        if (c == 27) {
            char a = getch(); if (a != '[') continue;
            char b = getch();
            if (b == 'A' && sel > 0) sel--;
            else if (b == 'B' && sel + 1 < n) sel++;
            continue;
        }
        if (c == 'q' || c == 'Q') { syscall(12, 0, 0); return; }
        if ((c == 'd' || c == 'D') && n) { syscall(15, (int)names[sel], 0); continue; }
        if (c == '\r' && n) {
            syscall(12, 0, 0);
            text(0, 1, names[sel], 0xFFE0, 0x0000);
            char buf[512]; int total = 0;
            int fd = syscall(4, (int)names[sel], 0);
            if (fd >= 0) {
                for (;;) {
                    int k = syscall(5, fd, (int)(buf + total));
                    if (k <= 0 || total + k > 512) break;
                    total += k;
                }
                syscall(6, fd, 0);
            }
            int col = 0, row = 3;
            for (int i = 0; i < total && row < ROWS - 2; i++) {
                char ch = buf[i];
                if (ch == '\n') { row++; col = 0; continue; }
                if (ch == '\r') { col = 0; continue; }
                char s[2]; s[0] = ch; s[1] = 0;
                text(col, row, s, 0xFFFF, 0x0000);
                col++; if (col >= COLS) { col = 0; row++; }
            }
            text(0, ROWS - 2, "press any key", 0x07FF, 0x0000);
            getch();
        }
    }
}

static void exec_cmd(const char *cmd) {
    if (streq(cmd, "help"))
        print("help about ls fm cat echo rm ps spawn kill progs ticks sys\r\n     clear cls gfx regs mirror crash peek poke hw\r\n");
    else if (streq(cmd, "about")) print("LemonOS (LOS) 2.0.0 - my own operating system\r\n");
    else if (streq(cmd, "clear")) print("\x1b[2J\x1b[H");
    else if (streq(cmd, "cls")) { syscall(12, 0, 0); print("cleared\r\n"); }
    else if (streq(cmd, "ticks")) {
        unsigned t = (unsigned)syscall(3, 0, 0);
        putdec(t / 10); putch('.'); putdec(t % 10); print(" sec\r\n");
    }
    else if (streq(cmd, "ps")) ps_list();
    else if (streq(cmd, "progs")) {
        for (unsigned i = 0; i < NPROG; i++) { print(programs[i].name); print("\r\n"); }
    }
    else if (starts_with(cmd, "spawn ")) {
        int pid = syscall(17, (int)(cmd + 6), 0);
        if (pid < 0) print("cannot spawn\r\n");
        else { print("started pid "); putdec(pid); print("\r\n"); }
    }
    else if (starts_with(cmd, "kill ")) {
        if (syscall(20, (int)uatoi(cmd + 5), 0) < 0) print("no such process\r\n");
        else print("killed\r\n");
    }
    else if (streq(cmd, "sys")) {
        print("syscalls="); putdec((unsigned)syscall(10, 0, 0));
        print(" aborts="); putdec((unsigned)syscall(10, 1, 0)); print("\r\n");
    }
    else if (streq(cmd, "mirror")) {
        *(volatile unsigned int *)0x20000000 = 0xDEADBEEF;
        print("virt="); puthex(*(volatile unsigned int *)0x20000000);
        print(" phys="); puthex(*(volatile unsigned int *)0x00200000); print("\r\n");
    }
    else if (streq(cmd, "ls")) ls();
    else if (streq(cmd, "fm")) fm();
    else if (streq(cmd, "cat")) print("usage: cat <file>\r\n");
    else if (starts_with(cmd, "cat ")) cat(cmd + 4);
    else if (starts_with(cmd, "rm ")) {
        if (syscall(15, (int)(cmd + 3), 0) < 0) print("not found\r\n");
        else print("removed\r\n");
    }
    else if (starts_with(cmd, "echo ")) {
        int sep = find_sub(cmd, " > ");
        if (sep < 0) { print(cmd + 5); print("\r\n"); }
        else echo_to(cmd, sep);
    }
    else if (streq(cmd, "crash")) {
        print("reading unmapped 0x30000000...\r\n");
        volatile unsigned v = *(volatile unsigned int *)0x30000000;
        (void)v;
        print("no abort (unexpected)\r\n");
    }
    else if (streq(cmd, "peek")) {
        print("user reads kernel data...\r\n");
        volatile unsigned v = ticks;
        print("value="); puthex(v); print("  PROTECTION FAILED\r\n");
    }
    else if (streq(cmd, "poke")) {
        print("user writes kernel data...\r\n");
        ticks = 0;
        print("write done  PROTECTION FAILED\r\n");
    }
    else if (streq(cmd, "hw")) {
        print("user writes UART directly...\r\n");
        *(volatile unsigned int *)0x101f1000 = 'X';
        print("write done  PROTECTION FAILED\r\n");
    }
    else if (streq(cmd, "regs")) {
        print("SCTLR="); puthex((unsigned)syscall(9, 0, 0)); print("\r\n");
        print("DACR ="); puthex((unsigned)syscall(9, 1, 0)); print("\r\n");
        print("TTBR0="); puthex((unsigned)syscall(9, 2, 0)); print("\r\n");
    }
    else if (streq(cmd, "gfx")) { gfx_demo(); print("drawn\r\n"); }
    else if (cmd[0]) print("unknown command\r\n");
}

void shell(void) {
    char cmd[64]; int len = 0, pos = 0;
    char hist[8][64]; int hlen[8]; int htotal = 0, hsel = -1;
    print("\r\nLemonOS (LOS) 2.0.0\r\n> ");
    for (;;) {
        char c = getch();
        if (c == 27) {
            char a = getch();
            if (a != '[') continue;
            char b = getch();
            if (b == 'A') {
                int avail = htotal < 8 ? htotal : 8;
                if (hsel + 1 < avail) {
                    hsel++;
                    int idx = (htotal - 1 - hsel) % 8;
                    len = hlen[idx];
                    for (int i = 0; i < len; i++) cmd[i] = hist[idx][i];
                    pos = len; redraw(cmd, len, pos);
                }
            } else if (b == 'B') {
                if (hsel > 0) {
                    hsel--;
                    int idx = (htotal - 1 - hsel) % 8;
                    len = hlen[idx];
                    for (int i = 0; i < len; i++) cmd[i] = hist[idx][i];
                    pos = len;
                } else { hsel = -1; len = 0; pos = 0; }
                redraw(cmd, len, pos);
            } else if (b == 'C') { if (pos < len) { pos++; move_to(2 + pos); } }
            else if (b == 'D') { if (pos > 0) { pos--; move_to(2 + pos); } }
            continue;
        }
        if (c == '\r') {
            print("\r\n");
            cmd[len] = 0;
            if (len > 0) {
                int idx = htotal % 8;
                for (int i = 0; i < len; i++) hist[idx][i] = cmd[i];
                hlen[idx] = len; htotal++;
            }
            hsel = -1;
            exec_cmd(cmd);
            len = 0; pos = 0;
            print("> ");
            continue;
        }
        if (c == 8 || c == 127) {
            if (pos > 0) {
                for (int i = pos - 1; i < len - 1; i++) cmd[i] = cmd[i + 1];
                len--; pos--; redraw(cmd, len, pos);
            }
            continue;
        }
        if (c >= 32 && c < 127 && len < 40) {
            for (int i = len; i > pos; i--) cmd[i] = cmd[i - 1];
            cmd[pos] = c; len++; pos++;
            redraw(cmd, len, pos);
        }
    }
}

static unsigned read_dfsr(void) { unsigned v; __asm__ volatile("mrc p15, 0, %0, c5, c0, 0" : "=r"(v)); return v; }
static unsigned read_dfar(void) { unsigned v; __asm__ volatile("mrc p15, 0, %0, c6, c0, 0" : "=r"(v)); return v; }

void c_data_abort(unsigned addr) {
    unsigned dfsr = read_dfsr(), dfar = read_dfar();
    aborts++;
    kprint("\r\n\r\n*** DATA ABORT ***\r\n");
    kprint("fault address = "); kputhex(dfar); kprint("\r\n");
    kprint("status (DFSR) = "); kputhex(dfsr); kprint("\r\n");
    kprint("instruction   = "); kputhex(addr); kprint("\r\n");
    if (cur == 0) {
        kprint("shell fault - restarting shell\r\n");
        enter_user(USTK_TOP(0), (unsigned int)shell);
    }
    kprint("killed pid "); kputdec(cur); kprint(" ("); kprint(proc[cur].name); kprint(")\r\n");
    proc[cur].used = 0;
    int n = next_used(cur);
    cur = n;
    if (proc[n].sp) resume_ctx((unsigned int)proc[n].sp);
    enter_user(USTK_TOP(0), (unsigned int)shell);
}

void kmain(void) {
    mmu_init(); fs_init(); tasks_init(); timer_init();
    fb_init(); fb_clear(0);
    cur_col = 0; cur_row = 1;
    status_draw();
    enter_user(USTK_TOP(0), (unsigned int)shell);
}