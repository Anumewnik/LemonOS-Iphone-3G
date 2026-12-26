#include "los.h"

/* ========================================================================
 *  LemonOS Standard 4.2 — user space: shell, desktop and applications
 *
 *  NOTE: user-mode code must not use writable static data: the kernel
 *  image page is mapped read-only for user mode.  All state lives on the
 *  stack or in the shared scratch area at USCRATCH_ADDR.
 * ======================================================================== */

/* ---------------- tiny user-land library ---------------- */

static void putch(char c) { syscall(SYS_PUTC, (unsigned char)c, 0); }
static int  key_avail(void) { return syscall(SYS_GETC, 0, 0); }
static char getch(void) {
    int c;
    do { c = syscall(SYS_GETC, 0, 0); if (c < 0) syscall(SYS_YIELD, 0, 0); } while (c < 0);
    return (char)c;
}
static void print(const char *s) { syscall(SYS_WRITE, (int)s, (int)kstrlen(s)); }
static void putdec(unsigned n) {
    char b[12]; int i = 0;
    do { b[i++] = '0' + n % 10; n /= 10; } while (n);
    char o[12]; int k = 0;
    while (i) o[k++] = b[--i];
    o[k] = 0; print(o);
}
static void putdeci(int n) {
    if (n < 0) { putch('-'); putdec((unsigned)(-n)); }
    else putdec((unsigned)n);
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
static unsigned uatoi(const char *s) {
    unsigned n = 0;
    while (*s >= '0' && *s <= '9') { n = n * 10 + (*s - '0'); s++; }
    return n;
}
static int sapp(char *d, int k, const char *s) { while (*s) d[k++] = *s++; return k; }
static int snum2(char *d, int k, unsigned n) {
    char b[12]; int i = 0;
    do { b[i++] = '0' + n % 10; n /= 10; } while (n);
    while (i) d[k++] = b[--i];
    return k;
}

/* ---------------- graphical primitives (pixel based) ---------------- */

static void draw_rect(int x, int y, int w, int h, unsigned color) {
    struct GfxReq r; r.x = x; r.y = y; r.w = w; r.h = h; r.color = color;
    syscall(SYS_RECT, (int)&r, 0);
}
static void btext(int x, int y, int scale, const char *s, unsigned fg, unsigned bg) {
    struct BigText t; t.x = x; t.y = y; t.scale = scale; t.s = s; t.fg = fg; t.bg = bg;
    syscall(SYS_BIGTEXT, (int)&t, 0);
}
static void text(int col, int row, const char *s, unsigned fg, unsigned bg) {
    struct TextReq t; t.col = col; t.row = row; t.s = s; t.fg = fg; t.bg = bg;
    syscall(SYS_TEXT, (int)&t, 0);
}
static void clear_screen(void) { syscall(SYS_CLEARSCR, 1, 0); }   /* console, cursor hidden */
static void console_screen(void) { syscall(SYS_CLEARSCR, 0, 0); } /* console, cursor shown */

/* ---------------- key decoding (ANSI sequences + PS/2 keys) ---------------- */

#define K_UP    0x101
#define K_DOWN  0x102
#define K_LEFT  0x103
#define K_RIGHT 0x104
#define K_DEL   0x105

struct KeyIn { int state; unsigned t0; };

/* Non-blocking.  Returns 0 if nothing, else an ASCII code or K_*. */
static int key_poll(struct KeyIn *k) {
    for (;;) {
        int c = syscall(SYS_GETC, 0, 0);
        if (c < 0) {
            if (k->state == 1 &&
                (k->t0 - (unsigned)syscall(SYS_UTIME, 0, 0)) > 120000u) {
                k->state = 0;
                return 27;                     /* a bare ESC key */
            }
            return 0;
        }
        if (k->state == 0) {
            if (c == 27) { k->state = 1; k->t0 = (unsigned)syscall(SYS_UTIME, 0, 0); continue; }
            return c;
        }
        if (k->state == 1) {
            if (c == '[') { k->state = 2; continue; }
            k->state = 0;
            return c;
        }
        if (k->state == 2) {
            if (c == 'A') { k->state = 0; return K_UP; }
            if (c == 'B') { k->state = 0; return K_DOWN; }
            if (c == 'C') { k->state = 0; return K_RIGHT; }
            if (c == 'D') { k->state = 0; return K_LEFT; }
            if (c == '3') { k->state = 3; continue; }
            k->state = 0;
            continue;
        }
        k->state = 0;                          /* state 3: expect '~' */
        if (c == '~') return K_DEL;
    }
}
/* Blocking variant. */
static int key_get(struct KeyIn *k) {
    for (;;) {
        int c = key_poll(k);
        if (c) return c;
        syscall(SYS_YIELD, 0, 0);
    }
}

/* ---------------- expression evaluator: + - * / % ( ) ---------------- */

struct Eval { const char *p; int err; };

static void ev_skip(struct Eval *e) { while (*e->p == ' ') e->p++; }
static int ev_expr(struct Eval *e);

static int ev_factor(struct Eval *e) {
    ev_skip(e);
    if (*e->p == '-') { e->p++; return -ev_factor(e); }
    if (*e->p == '+') { e->p++; return ev_factor(e); }
    if (*e->p == '(') {
        e->p++;
        int v = ev_expr(e);
        ev_skip(e);
        if (*e->p == ')') e->p++; else e->err = 1;
        return v;
    }
    if (*e->p >= '0' && *e->p <= '9') {
        int v = 0;
        while (*e->p >= '0' && *e->p <= '9') { v = v * 10 + (*e->p - '0'); e->p++; }
        return v;
    }
    e->err = 1;
    return 0;
}
static int ev_term(struct Eval *e) {
    int v = ev_factor(e);
    while (!e->err) {
        ev_skip(e);
        char c = *e->p;
        if (c == '*') { e->p++; v *= ev_factor(e); }
        else if (c == '/') {
            e->p++;
            int d = ev_factor(e);
            if (d == 0) { e->err = 2; return 0; }
            v /= d;
        } else if (c == '%') {
            e->p++;
            int d = ev_factor(e);
            if (d == 0) { e->err = 2; return 0; }
            v %= d;
        } else break;
    }
    return v;
}
static int ev_expr(struct Eval *e) {
    int v = ev_term(e);
    while (!e->err) {
        ev_skip(e);
        char c = *e->p;
        if (c == '+') { e->p++; v += ev_term(e); }
        else if (c == '-') { e->p++; v -= ev_term(e); }
        else break;
    }
    return v;
}
/* returns value; *err: 0 ok, 1 syntax error, 2 division by zero */
static int eval_str(const char *s, int *err) {
    struct Eval e; e.p = s; e.err = 0;
    int v = ev_expr(&e);
    ev_skip(&e);
    if (!e.err && *e.p) e.err = 1;
    *err = e.err;
    return v;
}

/* ---------------- date helpers ---------------- */

static const char *const wd_names[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
static const char *const mo_names[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

static void print_date(unsigned ep, int tz) {
    int y, mo, d, h, mi, s;
    los_civil(ep, tz, &y, &mo, &d, &h, &mi, &s);
    putdec((unsigned)y); putch('-');
    if (mo < 10) putch('0'); putdec((unsigned)mo); putch('-');
    if (d < 10) putch('0'); putdec((unsigned)d);
    putch(' ');
    if (h < 10) putch('0'); putdec((unsigned)h); putch(':');
    if (mi < 10) putch('0'); putdec((unsigned)mi); putch(':');
    if (s < 10) putch('0'); putdec((unsigned)s);
    print(" "); print(wd_names[los_wday(ep, tz)]);
}

/* ======================================================================== */
/*  Shell commands (console)                                                */
/* ======================================================================== */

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
    if (len) syscall(SYS_WRITE, (int)cmd, len);
    print("        ");
    move_to(2 + pos);
}

static void ls(void) {
    char name[32];
    for (int i = 0; ; i++) {
        if (!syscall(SYS_DIRENT, i, (int)name)) break;
        print(name); print("  ");
        putdec((unsigned)syscall(SYS_SIZE, i, 0)); print(" bytes\r\n");
    }
}
static void cat(const char *name) {
    int fd = syscall(SYS_OPEN, (int)name, 0);
    if (fd < 0) { print("file not found\r\n"); return; }
    char buf[64];
    for (;;) {
        int n = syscall(SYS_READ, fd, (int)buf);
        if (n <= 0) break;
        syscall(SYS_WRITE, (int)buf, n);
    }
    syscall(SYS_CLOSE, fd, 0);
}
static void echo_cmd(const char *arg) {
    const char *gt = 0;
    for (int i = 0; arg[i]; i++) if (arg[i] == '>') { gt = arg + i; break; }
    if (!gt) { print(arg); print("\r\n"); return; }
    const char *f = gt + 1;
    while (*f == ' ') f++;
    if (!*f) { print("usage: echo text > file\r\n"); return; }
    int tlen = (int)(gt - arg);
    while (tlen > 0 && arg[tlen - 1] == ' ') tlen--;
    int fd = syscall(SYS_CREATE, (int)f, 0);
    if (fd < 0) { print("cannot create (read-only system file or disk full)\r\n"); return; }
    char buf[80];
    int n = tlen < 76 ? tlen : 76;
    for (int i = 0; i < n; i++) buf[i] = arg[i];
    buf[n] = '\r'; buf[n + 1] = '\n';
    struct IoReq r; r.fd = fd; r.buf = buf; r.len = n + 2;
    syscall(SYS_APPEND, (int)&r, 0);
    syscall(SYS_CLOSE, fd, 0);
    print("written\r\n");
}
static void rm_cmd(const char *name) {
    int r = syscall(SYS_REMOVE, (int)name, 0);
    if (r == 0) print("removed\r\n");
    else if (r == -2) print("read-only system file\r\n");
    else print("no such file\r\n");
}
static void ps_list(void) {
    struct ProcInfo p;
    print("PID NAME       SLICES  COUNT\r\n");
    for (int i = 0; i < NPROC; i++) {
        if (!syscall(SYS_PROCINFO, i, (int)&p)) break;
        if (!p.used) continue;
        putdec((unsigned)p.pid); print("   ");
        print(p.name);
        for (unsigned k = kstrlen(p.name); k < 11; k++) putch(' ');
        putdec(p.slices); print("  ");
        putdec(p.count); print("\r\n");
    }
}
static void gfx_demo(void) {
    static const unsigned bars[8] = {
        0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000
    };
    for (int i = 0; i < 8; i++) draw_rect(i * 80, CH, 80, 220, bars[i]);
    draw_rect(160, 300, 320, 120, 0xFFFF);
    draw_rect(180, 320, 280, 80, 0x001F);
    btext(180, 345, 3, "LEMONOS", 0xFFFF, 0x001F);
}
static void sysinfo(void) {
    print("LemonOS Standard " LOS_VER "\r\n");
    print("Architecture: ARM (ARM1176-compatible build)\r\n");
    print("Machine profile: QEMU VersatilePB\r\n");
    print("Framebuffer: 640x480 RGB565 @ 0x500000\r\n");
    print("RAM configured: 128 MiB\r\n");
    print("Processes: "); putdec((unsigned)proc_count()); print(" / "); putdec(NPROC); print("\r\n");
    print("Filesystem: RAM disk, "); putdec(NFILE); print(" slots x "); putdec(DATALEN); print(" B\r\n");
    unsigned ep = (unsigned)syscall(SYS_RTC, 0, 0);
    if (ep) { print("RTC: "); print_date(ep, LOS_TZ); print("\r\n"); }
    print("Note: not yet a native iPhone 3G boot image.\r\n");
}
static void cmd_date(void) {
    unsigned ep = (unsigned)syscall(SYS_RTC, 0, 0);
    if (!ep) { print("RTC not available\r\n"); return; }
    print("local (UTC+8): "); print_date(ep, LOS_TZ); print("\r\n");
    print("UTC          : "); print_date(ep, 0); print("\r\n");
}
static void calculator(const char *expr) {
    int err = 0;
    int v = eval_str(expr, &err);
    if (err == 2) { print("division by zero\r\n"); return; }
    if (err) { print("syntax error: use numbers, + - * / % and ( )\r\n"); return; }
    print("= "); putdeci(v); print("\r\n");
}
static void cmd_mem(void) {
    print("Memory map (identity mapped, MMU on):\r\n");
    print("  0x00000000  vectors\r\n");
    print("  0x00010000  kernel image (user read-only)\r\n");
    print("  0x00300000  per-process counters, stacks, scratch (shared)\r\n");
    print("  0x00500000  framebuffer 640x480x16\r\n");
    print("  0x07000000  IRQ stack    0x08000000  SVC stack\r\n");
    print("  0x10006000  PL050 keyboard / mouse\r\n");
    print("  0x10140000  VIC   0x101E2000 timers  0x101E8000 RTC\r\n");
    print("  0x101F1000  UART0\r\n");
}
static void cmd_regs(void) {
    print("SCTLR="); puthex((unsigned)syscall(SYS_CPUREG, 0, 0)); print("\r\n");
    print("DACR ="); puthex((unsigned)syscall(SYS_CPUREG, 1, 0)); print("\r\n");
    print("TTBR0="); puthex((unsigned)syscall(SYS_CPUREG, 2, 0)); print("\r\n");
}

/* live uptime clock (console) */
static void live_clock(void) {
    console_screen();
    text(2, 2, "LEMONOS CLOCK", 0xFFE0, 0x0000);
    text(2, 4, "System uptime", 0x07FF, 0x0000);
    for (int i = 0; i < 50; i++) {
        unsigned t = (unsigned)syscall(SYS_TICKS, 0, 0);
        char line[32] = "Elapsed: "; int k = 9;
        unsigned sec = t / 10; char d[12]; int n = 0;
        do { d[n++] = '0' + sec % 10; sec /= 10; } while (sec);
        while (n) line[k++] = d[--n];
        line[k++] = 's'; line[k] = 0;
        text(2, 6, line, 0xFFFF, 0x0000);
        for (volatile int wait = 0; wait < 250000; wait++) {}
        if (syscall(SYS_GETC, 0, 0) >= 0) { (void)getch(); break; }
    }
    console_screen();
}

static void show_menu(void) {
    console_screen();
    text(2, 2, "LEMONOS STANDARD " LOS_VER, 0xFFE0, 0x001F);
    text(2, 4, "SYSTEM", 0x07FF, 0x0000);
    text(2, 5, "help     - command list", 0xFFFF, 0x0000);
    text(2, 6, "about    - about LemonOS", 0xFFFF, 0x0000);
    text(2, 7, "info     - system information", 0xFFFF, 0x0000);
    text(2, 8, "date     - real time clock", 0xFFFF, 0x0000);
    text(2, 9, "ps       - running processes", 0xFFFF, 0x0000);
    text(2, 11, "APPS", 0x07FF, 0x0000);
    text(2, 12, "calc     - calculator (calc 8 * 7)", 0xFFFF, 0x0000);
    text(2, 13, "clock    - live uptime clock", 0xFFFF, 0x0000);
    text(2, 14, "fm       - file manager", 0xFFFF, 0x0000);
    text(2, 15, "desktop  - graphical home screen", 0xFFFF, 0x0000);
    text(2, 16, "gfx      - graphics demo", 0xFFFF, 0x0000);
    text(2, 18, "TOOLS", 0x07FF, 0x0000);
    text(2, 19, "ls / cat / echo / rm", 0xFFFF, 0x0000);
    text(2, 20, "spawn counter|blink / kill PID", 0xFFFF, 0x0000);
    text(2, 22, "Press any key to return", 0xFFE0, 0x0000);
    (void)getch(); console_screen();
}

/* ======================================================================== */
/*  File manager (console)                                                  */
/* ======================================================================== */

static void fm(void) {
    int sel = 0;
    struct KeyIn kin; kin.state = 0; kin.t0 = 0;
    console_screen();
    for (;;) {
        char names[NFILE][32]; int sizes[NFILE]; int n = 0;
        for (int i = 0; i < NFILE; i++) {
            if (!syscall(SYS_DIRENT, i, (int)names[i])) break;
            sizes[i] = syscall(SYS_SIZE, i, 0);
            n++;
        }
        if (sel >= n) sel = n ? n - 1 : 0;
        console_screen();
        text(0, 1, "LemonOS File Manager", 0xFFE0, 0x0000);
        text(0, 2, "------------------------------", 0x7BEF, 0x0000);
        for (int i = 0; i < n; i++) {
            char line[64]; int k = 0;
            for (int j = 0; names[i][j]; j++) line[k++] = names[i][j];
            while (k < 20) line[k++] = ' ';
            unsigned v = (unsigned)sizes[i]; char d[12]; int m = 0;
            do { d[m++] = '0' + v % 10; v /= 10; } while (v);
            while (m) line[k++] = d[--m];
            line[k++] = ' '; line[k++] = 'B'; line[k] = 0;
            text(0, 3 + i, line,
                 i == sel ? 0x0000 : 0xFFFF,
                 i == sel ? 0xFFE0 : 0x0000);
        }
        if (!n) text(0, 3, "(empty)", 0x7BEF, 0x0000);
        text(0, ROWS - 2, "Up/Down  Enter=view  D=delete  Q=quit", 0x07FF, 0x0000);

        int k = key_get(&kin);
        if (k == K_UP) { if (sel > 0) sel--; continue; }
        if (k == K_DOWN) { if (sel + 1 < n) sel++; continue; }
        if (k == 'q' || k == 'Q' || k == 27) { console_screen(); return; }
        if ((k == 'd' || k == 'D') && n) {
            int r = syscall(SYS_REMOVE, (int)names[sel], 0);
            if (r == -2) { text(0, ROWS - 1, "system file is read-only", 0xF800, 0x0000); }
            continue;
        }
        if ((k == '\r' || k == '\n') && n) {
            console_screen();
            text(0, 1, names[sel], 0xFFE0, 0x0000);
            char buf[DATALEN]; int total = 0;
            int fd = syscall(SYS_OPEN, (int)names[sel], 0);
            if (fd >= 0) {
                for (;;) {
                    int k = syscall(SYS_READ, fd, (int)(buf + total));
                    if (k <= 0 || total + k > DATALEN) break;
                    total += k;
                }
                syscall(SYS_CLOSE, fd, 0);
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
            (void)key_get(&kin);
        }
    }
}

/* ======================================================================== */
/*  Programs that can be spawned (syscall SYS_SPAWN)                        */
/* ======================================================================== */

static void prog_counter(void) {
    int pid = syscall(SYS_GETPID, 0, 0);
    for (;;) { for (volatile int i = 0; i < 50000; i++) PCNT(pid)++; syscall(SYS_YIELD, 0, 0); }
}
static void prog_blink(void) {
    int pid = syscall(SYS_GETPID, 0, 0);
    int on = 0;
    for (;;) {
        struct GfxReq r;
        r.x = 596; r.y = 40 + pid * 26; r.w = 32; r.h = 18;
        r.color = on ? 0x07E0 : 0x0000;
        syscall(SYS_RECT, (int)&r, 0);
        on = !on;
        for (volatile int i = 0; i < 400000; i++) PCNT(pid)++;
        syscall(SYS_YIELD, 0, 0);
    }
}
static void prog_crasher(void) {
    int pid = syscall(SYS_GETPID, 0, 0);
    for (int k = 0; k < 5; k++) { for (volatile int i = 0; i < 200000; i++) PCNT(pid)++; syscall(SYS_YIELD, 0, 0); }
    volatile unsigned v = *(volatile unsigned int *)0x30000000;
    (void)v;
    for (;;) syscall(SYS_YIELD, 0, 0);
}
static const struct { const char *name; prog_fn fn; } programs[] = {
    {"counter", prog_counter},
    {"blink",   prog_blink},
    {"crasher", prog_crasher},
};
#define NPROG (sizeof(programs)/sizeof(programs[0]))
prog_fn prog_lookup(const char *name) {
    for (unsigned i = 0; i < NPROG; i++)
        if (kstreq(name, programs[i].name)) return programs[i].fn;
    return 0;
}

/* ======================================================================== */
/*  Desktop state (kept in the shared scratch area)                         */
/* ======================================================================== */

#define CUR_W 12
#define CUR_H 19

struct DeskState {
    unsigned short bg[CUR_W * CUR_H];
    unsigned short out[CUR_W * CUR_H];
    int cur_x, cur_y;
    int sel;
    int mx, my;
    int was_down;
    int need_paint;
};

static const char *const cur_bmp[CUR_H] = {
    "X...........",
    "XX..........",
    "XoX.........",
    "XooX........",
    "XoooX.......",
    "XooooX......",
    "XoooooX.....",
    "XooooooX....",
    "XoooooooX...",
    "XooooooooX..",
    "XoooooooooX.",
    "XooooooooooX",
    "XoooooXXXXXX",
    "XooXoooX....",
    "XoX.XoooX...",
    "XX..XoooX...",
    "X....XoooX..",
    ".....XoooX..",
    "......XXX...",
};

static void cursor_hide(struct DeskState *d) {
    if (d->cur_x < 0) return;
    struct Blit b; b.x = d->cur_x; b.y = d->cur_y; b.w = CUR_W; b.h = CUR_H; b.buf = d->bg;
    syscall(SYS_FBBLIT, (int)&b, 0);
    d->cur_x = -1;
}
static void cursor_show(struct DeskState *d, int x, int y) {
    if (x < 0) x = 0; if (y < 0) y = 0;
    if (x > FB_W - CUR_W) x = FB_W - CUR_W;
    if (y > FB_H - CUR_H) y = FB_H - CUR_H;
    struct Blit b; b.x = x; b.y = y; b.w = CUR_W; b.h = CUR_H; b.buf = d->bg;
    syscall(SYS_FBGRAB, (int)&b, 0);
    for (int i = 0; i < CUR_W * CUR_H; i++) d->out[i] = d->bg[i];
    for (int j = 0; j < CUR_H; j++) {
        const char *s = cur_bmp[j];
        for (int i = 0; i < CUR_W && s[i]; i++) {
            if (s[i] == 'X') d->out[j * CUR_W + i] = 0xFFFF;
            else if (s[i] == 'o') d->out[j * CUR_W + i] = 0x0000;
        }
    }
    b.buf = d->out;
    syscall(SYS_FBBLIT, (int)&b, 0);
    d->cur_x = x; d->cur_y = y;
}

/* ---------------- desktop layout ---------------- */

#define NAPPS 8
#define TILE  88
#define ICOLS 4
#define IX(c) (78 + (c) * 132)
#define IY(r) (70 + (r) * 136)

static void app_calc(void);
static void app_clock(void);
static void app_files(void);
static void app_notes(void);
static void app_snake(void);
static void app_info(void);
static void app_help(void);
static void app_tools(void);

struct AppDef { const char *name; const char *sym; unsigned color; void (*fn)(void); };
static const struct AppDef apps[NAPPS] = {
    { "CALC",  "+", 0xFC60, app_calc  },
    { "CLOCK", "T", 0x2BDF, app_clock },
    { "FILES", "F", 0xF645, app_files },
    { "NOTES", "N", 0x3E4A, app_notes },
    { "SNAKE", "S", 0x04B2, app_snake },
    { "INFO",  "i", 0x91F9, app_info  },
    { "HELP",  "?", 0xD986, app_help  },
    { "TOOLS", "*", 0x7BDF, app_tools },
};

static unsigned lerp565(unsigned a, unsigned b, int t, int n) {
    int ar = (int)((a >> 11) & 31), ag = (int)((a >> 5) & 63), ab = (int)(a & 31);
    int br = (int)((b >> 11) & 31), bg = (int)((b >> 5) & 63), bb = (int)(b & 31);
    int r = ar + (br - ar) * t / n;
    int g = ag + (bg - ag) * t / n;
    int bl = ab + (bb - ab) * t / n;
    return (unsigned)((r << 11) | (g << 5) | bl);
}

static void rrect(int x, int y, int w, int h, unsigned c) {
    draw_rect(x + 2, y, w - 4, h, c);
    draw_rect(x, y + 2, w, h - 4, c);
    draw_rect(x + 1, y + 1, w - 2, h - 2, c);
}

static void draw_icon_tile(int i, int sel) {
    int x = IX(i % ICOLS), y = IY(i / ICOLS);
    if (sel) rrect(x - 5, y - 5, TILE + 10, TILE + 10, 0xFFFF);
    rrect(x, y, TILE, TILE, apps[i].color);
    btext(x + 34, y + 30, 4, apps[i].sym, 0xFFFF, apps[i].color | 0x80000000u);
    int lw = (int)kstrlen(apps[i].name) * 12;
    btext(x + (TILE - lw) / 2, y + 92, 1, apps[i].name, sel ? 0xFFE0 : 0xFFFF, 0x80000000u);
}

static void paint_desktop(int sel) {
    for (int i = 0; i < 23; i++)
        draw_rect(0, 16 + i * 20, FB_W, 20, lerp565(0x09EF, 0x45BC, i, 22));
    rrect(16, 348, 608, 66, 0x10A2);
    btext(86, 374, 1, "ARROWS: select   ENTER: open   Q: shell", 0xFFFF, 0x80000000u);
    btext(206, 440, 1, "LemonOS Standard " LOS_VER, 0xE71C, 0x80000000u);
    for (int i = 0; i < NAPPS; i++) draw_icon_tile(i, i == sel);
}

static int hit_icon(int x, int y) {
    for (int i = 0; i < NAPPS; i++) {
        int ix = IX(i % ICOLS), iy = IY(i / ICOLS);
        if (x >= ix - 6 && x < ix + TILE + 6 && y >= iy - 6 && y < iy + TILE + 22) return i;
    }
    return -1;
}

/* ---------------- shared app chrome ---------------- */

static void app_title(const char *title) {
    clear_screen();
    draw_rect(0, 16, FB_W, 28, 0x0A48);
    btext(10, 22, 1, title, 0xFFFF, 0x80000000u);
    btext(FB_W - 10 - 11 * 12, 22, 1, "ESC/Q: back", 0x7BEF, 0x80000000u);
}

/* ======================================================================== */
/*  Desktop applications                                                    */
/* ======================================================================== */

/* ---- interactive calculator ---- */
static int is_eval_char(int c) {
    return (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '*' ||
           c == '/' || c == '%' || c == '(' || c == ')' || c == '.' || c == ' ';
}

static void app_calc(void) {
    char expr[41]; int len = 0;
    int err = 0, has_res = 0, res = 0;
    char resbuf[24]; resbuf[0] = 0;
    struct KeyIn kin; kin.state = 0; kin.t0 = 0;

    app_title("CALCULATOR");
    for (;;) {
        draw_rect(40, 70, 560, 96, 0x10A4);
        int n = len > 20 ? 20 : len;
        char shown[22];
        for (int i = 0; i < n; i++) shown[i] = expr[len - n + i];
        shown[n] = 0;
        btext(56, 100, 3, n ? shown : "0", 0xFFFF, 0x80000000u);
        draw_rect(56 + (n ? n : 1) * 18, 100, 3, 22, 0xFFFF);
        draw_rect(40, 184, 560, 44, 0x000000);
        if (has_res) btext(56, 190, 2, resbuf, err ? 0xF800 : 0x07E0, 0x80000000u);
        btext(40, 260, 1, "Type an expression, ENTER = evaluate.", 0x7BEF, 0x80000000u);
        btext(40, 280, 1, "Operators: + - * / % and parentheses ( ).", 0x7BEF, 0x80000000u);
        btext(40, 300, 1, "Example: (12 + 3) * 4 - 1", 0x7BEF, 0x80000000u);

        int k = key_get(&kin);
        if (k == 27 || k == 'q' || k == 'Q') return;
        if (k == '\r' || k == '\n') {
            expr[len] = 0;
            res = eval_str(expr, &err);
            has_res = 1;
            resbuf[0] = 0;
            int p = 0;
            if (err == 2) { p = sapp(resbuf, p, "division by zero"); }
            else if (err) { p = sapp(resbuf, p, "syntax error"); }
            else if (res < 0) { resbuf[p++] = '-'; p = snum2(resbuf, p, (unsigned)(-res)); }
            else p = snum2(resbuf, p, (unsigned)res);
            resbuf[p] = 0;
            continue;
        }
        if (k == 127 || k == 8) { if (len > 0) len--; has_res = 0; continue; }
        if (k >= 32 && k < 127 && len < 40 && is_eval_char(k)) {
            expr[len++] = (char)k;
            has_res = 0;
        }
    }
}

/* ---- clock ---- */
static void app_clock(void) {
    struct KeyIn kin; kin.state = 0; kin.t0 = 0;
    unsigned last = 0xFFFFFFFFu, last_up = 0xFFFFFFFFu;

    clear_screen();
    draw_rect(0, 16, FB_W, 28, 0x0A48);
    btext(10, 22, 1, "CLOCK", 0xFFFF, 0x80000000u);
    btext(FB_W - 10 - 11 * 12, 22, 1, "any key: back", 0x7BEF, 0x80000000u);

    for (;;) {
        unsigned ep = (unsigned)syscall(SYS_RTC, 0, 0);
        unsigned up = (unsigned)syscall(SYS_TICKS, 0, 0);
        if (ep != last || (up / 10) != (last_up / 10)) {
            last = ep; last_up = up;
            draw_rect(0, 60, FB_W, 220, 0x000000);
            int y, mo, d, h, mi, s;
            los_civil(ep, LOS_TZ, &y, &mo, &d, &h, &mi, &s);
            char tb[12];
            tb[0] = (char)('0' + h / 10); tb[1] = (char)('0' + h % 10); tb[2] = ':';
            tb[3] = (char)('0' + mi / 10); tb[4] = (char)('0' + mi % 10); tb[5] = ':';
            tb[6] = (char)('0' + s / 10); tb[7] = (char)('0' + s % 10); tb[8] = 0;
            btext(200, 96, 5, tb, 0xFFFF, 0x80000000u);

            char db[24]; int k = 0;
            k = sapp(db, k, wd_names[los_wday(ep, LOS_TZ)]); db[k++] = ' ';
            if (d < 10) db[k++] = '0';
            k = snum2(db, k, (unsigned)d); db[k++] = ' ';
            k = sapp(db, k, mo_names[mo - 1]); db[k++] = ' ';
            k = snum2(db, k, (unsigned)y); db[k] = 0;
            btext(230, 160, 2, db, 0xFFE0, 0x80000000u);

            char ub[40]; int m = 0;
            m = sapp(ub, m, "uptime "); m = snum2(ub, m, up / 10);
            ub[m++] = '.'; m = snum2(ub, m, up % 10); m = sapp(ub, m, " s");
            m = sapp(ub, m, "   -   UTC+8");
            ub[m] = 0;
            btext(190, 210, 1, ub, 0x7BEF, 0x80000000u);
        }
        if (key_poll(&kin)) return;
        syscall(SYS_YIELD, 0, 0);
    }
}

/* ---- notes: a small text editor, saves to notes.txt ---- */
#define NOTES_MAX 1000

static void notes_render(const char *buf, int len, int cur, int dirty) {
    clear_screen();
    draw_rect(0, 16, FB_W, 28, 0x0A48);
    btext(10, 22, 1, "NOTES  -  notes.txt", 0xFFFF, 0x80000000u);
    btext(FB_W - 10 - 15 * 12, 22, 1, dirty ? "ESC: back  *" : "ESC: back   ", 0x7BEF, 0x80000000u);

    /* first pass: find the cell of the cursor */
    int col = 0, row = 0, ccol = 0, crow = 0;
    for (int i = 0; i <= len; i++) {
        if (i == cur) { ccol = col; crow = row; }
        if (i == len) break;
        char ch = buf[i];
        if (ch == '\r') continue;
        if (ch == '\n') { col = 0; row++; continue; }
        col++;
        if (col >= COLS) { col = 0; row++; }
    }
    int scroll = 0;
    if (crow > 21) scroll = crow - 21;

    /* second pass: draw text */
    col = 0; row = 0;
    for (int i = 0; i < len; i++) {
        char ch = buf[i];
        if (ch == '\r') continue;
        if (ch == '\n') { col = 0; row++; continue; }
        if (row - scroll >= 0 && row - scroll < 23) {
            char s[2]; s[0] = ch; s[1] = 0;
            btext(8 + col * 12, 54 + (row - scroll) * 16, 1, s, 0xFFFF, 0x00000000u);
        }
        col++;
        if (col >= COLS) { col = 0; row++; }
    }
    int vr = crow - scroll;
    if (vr >= 0 && vr < 23)
        draw_rect(8 + ccol * 12, 54 + vr * 16 + 14, 10, 2, 0xFFE0);

    btext(8, 448, 1, "ENTER=newline BACKSPACE arrows CTRL+S=save ESC=exit", 0x7BEF, 0x80000000u);
}

static void app_notes(void) {
    char *buf = (char *)USCRATCH_ADDR;
    int len = 0, cur = 0, dirty = 0;
    struct KeyIn kin; kin.state = 0; kin.t0 = 0;

    int fd = syscall(SYS_OPEN, (int)"notes.txt", 0);
    if (fd >= 0) {
        for (;;) {
            int n = syscall(SYS_READ, fd, (int)(buf + len));
            if (n <= 0 || len + n > NOTES_MAX) break;
            len += n;
        }
        syscall(SYS_CLOSE, fd, 0);
    }
    cur = len;

    for (;;) {
        notes_render(buf, len, cur, dirty);
        int k = key_get(&kin);
        if (k == 27) return;
        if (k == 19) {                                     /* Ctrl+S */
            int ofd = syscall(SYS_CREATE, (int)"notes.txt", 0);
            if (ofd >= 0) {
                struct IoReq r; r.fd = ofd; r.buf = buf; r.len = len;
                syscall(SYS_APPEND, (int)&r, 0);
                syscall(SYS_CLOSE, ofd, 0);
                dirty = 0;
            }
            continue;
        }
        if (k == '\r' || k == '\n') {
            if (len < NOTES_MAX) {
                for (int i = len; i > cur; i--) buf[i] = buf[i - 1];
                buf[cur] = '\n'; len++; cur++; dirty = 1;
            }
            continue;
        }
        if (k == 127 || k == 8) {
            if (cur > 0) {
                for (int i = cur - 1; i < len - 1; i++) buf[i] = buf[i + 1];
                len--; cur--; dirty = 1;
            }
            continue;
        }
        if (k == K_LEFT) { if (cur > 0) cur--; continue; }
        if (k == K_RIGHT) { if (cur < len) cur++; continue; }
        if (k == K_UP) {
            int ls = cur; while (ls > 0 && buf[ls - 1] != '\n') ls--;
            int c = cur - ls;
            if (ls == 0) continue;
            int pl = ls - 1; while (pl > 0 && buf[pl - 1] != '\n') pl--;
            int plen = (ls - 1) - pl;
            cur = pl + (c < plen ? c : plen);
            continue;
        }
        if (k == K_DOWN) {
            int ls = cur; while (ls > 0 && buf[ls - 1] != '\n') ls--;
            int c = cur - ls;
            int nl = cur; while (nl < len && buf[nl] != '\n') nl++;
            if (nl >= len) continue;
            int ns = nl + 1;
            int ne = ns; while (ne < len && buf[ne] != '\n') ne++;
            int nlen = ne - ns;
            cur = ns + (c < nlen ? c : nlen);
            continue;
        }
        if (k >= 32 && k < 127 && len < NOTES_MAX) {
            for (int i = len; i > cur; i--) buf[i] = buf[i - 1];
            buf[cur] = (char)k; len++; cur++; dirty = 1;
        }
    }
}

/* ---- files app == console file manager ---- */
static void app_files(void) { fm(); console_screen(); }

/* ---- snake ---- */
#define SN_COLS 34
#define SN_ROWS 21
#define SN_CELL 16
#define SN_X 48
#define SN_Y 64

static void sn_cell(int cx, int cy, unsigned color) {
    draw_rect(SN_X + cx * SN_CELL + 1, SN_Y + cy * SN_CELL + 1, SN_CELL - 2, SN_CELL - 2, color);
}

static void app_snake(void) {
    unsigned char *bx = (unsigned char *)USCRATCH_ADDR;
    unsigned char *by = (unsigned char *)(USCRATCH_ADDR + 1024);
    struct KeyIn kin; kin.state = 0; kin.t0 = 0;

    int best = 0;
restart: ;
    int len = 4, dir = 1, score = 0, alive = 1;
    int fx, fy;
    unsigned seed = (unsigned)syscall(SYS_UTIME, 0, 0) ^ ((unsigned)syscall(SYS_TICKS, 0, 0) << 7);

    for (int i = 0; i < len; i++) { bx[i] = (unsigned char)(8 + i); by[i] = 10; }
    seed = seed * 1103515245u + 12345u;
    fx = (int)((seed >> 16) % (SN_COLS - 2)) + 1;
    seed = seed * 1103515245u + 12345u;
    fy = (int)((seed >> 16) % (SN_ROWS - 2)) + 1;

    clear_screen();
    draw_rect(0, 16, FB_W, 28, 0x0A48);
    btext(10, 22, 1, "SNAKE", 0xFFFF, 0x80000000u);
    btext(FB_W - 10 - 11 * 12, 22, 1, "ESC/Q: back", 0x7BEF, 0x80000000u);
    draw_rect(SN_X - 2, SN_Y - 2, SN_COLS * SN_CELL + 4, 2, 0x7BEF);
    draw_rect(SN_X - 2, SN_Y + SN_ROWS * SN_CELL, SN_COLS * SN_CELL + 4, 2, 0x7BEF);
    draw_rect(SN_X - 2, SN_Y, 2, SN_ROWS * SN_CELL, 0x7BEF);
    draw_rect(SN_X + SN_COLS * SN_CELL, SN_Y, 2, SN_ROWS * SN_CELL, 0x7BEF);
    draw_rect(SN_X, SN_Y, SN_COLS * SN_CELL, SN_ROWS * SN_CELL, 0x0861);

    sn_cell(fx, fy, 0xF800);
    for (int i = 0; i < len; i++) sn_cell(bx[i], by[i], i == len - 1 ? 0xFFE0 : 0x07E0);

    char sb[24]; int sp = 0;
    sp = sapp(sb, sp, "SCORE "); sp = snum2(sb, sp, (unsigned)score);
    sp = sapp(sb, sp, "  BEST "); sp = snum2(sb, sp, (unsigned)best); sb[sp] = 0;
    draw_rect(196, 22, 290, 16, 0x0A48);
    btext(206, 22, 1, sb, 0xFFE0, 0x80000000u);

    int step_us = 150000;
    unsigned t0 = (unsigned)syscall(SYS_UTIME, 0, 0);

    while (alive) {
        int k = key_poll(&kin);
        if (k) {
            if (k == 27 || k == 'q' || k == 'Q') return;
            if ((k == K_UP || k == 'w' || k == 'W') && dir != 2) dir = 0;
            else if ((k == K_RIGHT || k == 'd' || k == 'D') && dir != 3) dir = 1;
            else if ((k == K_DOWN || k == 's' || k == 'S') && dir != 0) dir = 2;
            else if ((k == K_LEFT || k == 'a' || k == 'A') && dir != 1) dir = 3;
        }
        unsigned now = (unsigned)syscall(SYS_UTIME, 0, 0);
        if ((unsigned)(t0 - now) >= (unsigned)step_us) {
            t0 = now;
            int hx = bx[len - 1], hy = by[len - 1];
            int nx = hx, ny = hy;
            if (dir == 0) ny--; else if (dir == 1) nx++; else if (dir == 2) ny++; else nx--;
            if (nx < 0 || ny < 0 || nx >= SN_COLS || ny >= SN_ROWS) alive = 0;
            else for (int i = 1; i < len; i++)
                if (bx[i] == nx && by[i] == ny) { alive = 0; break; }

            if (alive) {
                if (nx == fx && ny == fy) {
                    if (len < 700) { bx[len] = (unsigned char)nx; by[len] = (unsigned char)ny; len++; }
                    score += 10;
                    for (int tries = 0; tries < 300; tries++) {
                        seed = seed * 1103515245u + 12345u;
                        int tx = (int)((seed >> 16) % (SN_COLS - 2)) + 1;
                        seed = seed * 1103515245u + 12345u;
                        int ty = (int)((seed >> 16) % (SN_ROWS - 2)) + 1;
                        int clash = 0;
                        for (int i = 0; i < len; i++) if (bx[i] == tx && by[i] == ty) { clash = 1; break; }
                        if (!clash) { fx = tx; fy = ty; break; }
                    }
                    sn_cell(fx, fy, 0xF800);
                    sn_cell(hx, hy, 0x07E0);
                    sn_cell(nx, ny, 0xFFE0);
                    if (step_us > 70000) step_us -= 4000;
                } else {
                    sn_cell(bx[0], by[0], 0x0861);
                    for (int i = 0; i < len - 1; i++) { bx[i] = bx[i + 1]; by[i] = by[i + 1]; }
                    bx[len - 1] = (unsigned char)nx; by[len - 1] = (unsigned char)ny;
                    sn_cell(hx, hy, 0x07E0);
                    sn_cell(nx, ny, 0xFFE0);
                }
                if (score > best) best = score;
                draw_rect(196, 22, 290, 16, 0x0A48);
                sp = 0; sp = sapp(sb, sp, "SCORE "); sp = snum2(sb, sp, (unsigned)score);
                sp = sapp(sb, sp, "  BEST "); sp = snum2(sb, sp, (unsigned)best); sb[sp] = 0;
                btext(206, 22, 1, sb, 0xFFE0, 0x80000000u);
            }
        }
        syscall(SYS_YIELD, 0, 0);
    }

    /* game over */
    draw_rect(170, 170, 300, 130, 0x1082);
    draw_rect(174, 174, 292, 122, 0x0A48);
    btext(220, 190, 2, "GAME OVER", 0xF800, 0x80000000u);
    char ob[32]; int op = 0;
    op = sapp(ob, op, "score "); op = snum2(ob, op, (unsigned)score);
    op = sapp(ob, op, "   best "); op = snum2(ob, op, (unsigned)best); ob[op] = 0;
    btext(242, 230, 1, ob, 0xFFFF, 0x80000000u);
    btext(212, 262, 1, "R: again    Q: exit", 0xFFE0, 0x80000000u);
    for (;;) {
        int k = key_get(&kin);
        if (k == 'r' || k == 'R') goto restart;
        if (k == 'q' || k == 'Q' || k == 27) return;
    }
}

/* ---- info ---- */
static void app_info(void) {
    int y, mo, d, h, mi, s;
    unsigned ep = (unsigned)syscall(SYS_RTC, 0, 0);
    unsigned up = (unsigned)syscall(SYS_TICKS, 0, 0);
    struct KeyIn kin; kin.state = 0;

    app_title("ABOUT LEMONOS");
    char line[96];

    btext(24, 62, 2, "LemonOS Standard " LOS_VER, 0xFFFF, 0x80000000u);

    int k = 0;
    k = sapp(line, k, "Machine : QEMU VersatilePB, ARM1176 (emulated)"); line[k] = 0;
    btext(24, 110, 1, line, 0x07FF, 0x80000000u);

    k = 0; k = sapp(line, k, "Memory  : 128 MiB RAM, fb 640x480 RGB565 @ 0x500000"); line[k] = 0;
    btext(24, 130, 1, line, 0xFFFF, 0x80000000u);

    k = 0; k = sapp(line, k, "Kernel  : MMU on, vectors @ 0, image @ 0x10000"); line[k] = 0;
    btext(24, 150, 1, line, 0xFFFF, 0x80000000u);

    k = 0; k = sapp(line, k, "Uptime  : "); k = snum2(line, k, up / 10);
    line[k++] = '.'; k = snum2(line, k, up % 10); k = sapp(line, k, " s"); line[k] = 0;
    btext(24, 170, 1, line, 0xFFFF, 0x80000000u);

    if (ep) {
        los_civil(ep, LOS_TZ, &y, &mo, &d, &h, &mi, &s);
        k = 0; k = sapp(line, k, "Date    : ");
        k = snum2(line, k, (unsigned)y); line[k++] = '-';
        if (mo < 10) line[k++] = '0'; k = snum2(line, k, (unsigned)mo); line[k++] = '-';
        if (d < 10) line[k++] = '0'; k = snum2(line, k, (unsigned)d); line[k++] = ' ';
        if (h < 10) line[k++] = '0'; k = snum2(line, k, (unsigned)h); line[k++] = ':';
        if (mi < 10) line[k++] = '0'; k = snum2(line, k, (unsigned)mi); line[k++] = ':';
        if (s < 10) line[k++] = '0'; k = snum2(line, k, (unsigned)s);
        k = sapp(line, k, " UTC+8"); line[k] = 0;
        btext(24, 190, 1, line, 0xFFFF, 0x80000000u);
    }

    k = 0; k = sapp(line, k, "Process : "); k = snum2(line, k, (unsigned)proc_count());
    k = sapp(line, k, " / "); k = snum2(line, k, NPROC); k = sapp(line, k, " active"); line[k] = 0;
    btext(24, 210, 1, line, 0xFFFF, 0x80000000u);

    k = 0; k = sapp(line, k, "Syscalls: "); k = snum2(line, k, (unsigned)syscall(SYS_STAT, 0, 0));
    k = sapp(line, k, "   Aborts: "); k = snum2(line, k, (unsigned)syscall(SYS_STAT, 1, 0)); line[k] = 0;
    btext(24, 230, 1, line, 0xFFFF, 0x80000000u);

    k = 0; k = sapp(line, k, "Input   : UART0 console, PL050 keyboard + PS/2 mouse"); line[k] = 0;
    btext(24, 250, 1, line, 0xFFFF, 0x80000000u);

    btext(24, 300, 1, "This is an educational hobby OS for QEMU.", 0x7BEF, 0x80000000u);
    btext(24, 320, 1, "Not an iPhone 3G firmware; real hardware unsupported.", 0x7BEF, 0x80000000u);
    btext(24, 420, 1, "press any key to return", 0xFFE0, 0x80000000u);

    (void)key_get(&kin);
}

/* ---- help ---- */
static void app_help(void) {
    struct KeyIn kin; kin.state = 0;
    app_title("HELP");
    btext(24, 60, 2, "Desktop", 0xFFE0, 0x80000000u);
    btext(24, 92, 1, "ARROWS or WASD : move the selection", 0xFFFF, 0x80000000u);
    btext(24, 110, 1, "ENTER or click : open the selected app", 0xFFFF, 0x80000000u);
    btext(24, 128, 1, "1..8           : open an app directly", 0xFFFF, 0x80000000u);
    btext(24, 146, 1, "Q or ESC       : back to the shell", 0xFFFF, 0x80000000u);
    btext(24, 164, 1, "Mouse          : hover highlights, click opens", 0xFFFF, 0x80000000u);

    btext(24, 200, 2, "Shell", 0xFFE0, 0x80000000u);
    btext(24, 232, 1, "help about info date ticks sys regs mem ps progs", 0xFFFF, 0x80000000u);
    btext(24, 250, 1, "ls cat rm echo  (echo text > file)  calc 2 * (3 + 4)", 0xFFFF, 0x80000000u);
    btext(24, 268, 1, "desktop menu clock fm gfx clear cls reboot", 0xFFFF, 0x80000000u);
    btext(24, 286, 1, "spawn counter|blink|crasher   kill PID", 0xFFFF, 0x80000000u);
    btext(24, 304, 1, "TAB completes, UP/DOWN history, CTRL+L clears", 0xFFFF, 0x80000000u);

    btext(24, 350, 1, "RAM disk: 12 files x 1024 B, cleared on reboot.", 0x7BEF, 0x80000000u);
    btext(24, 420, 1, "press any key to return", 0xFFE0, 0x80000000u);
    (void)key_get(&kin);
}

/* ---- tools: processes + spawn/kill ---- */
static void app_tools(void) {
    struct KeyIn kin; kin.state = 0; kin.t0 = 0;
    unsigned last = 0xFFFFFFFFu;
    app_title("TOOLS");
    for (;;) {
        unsigned t = (unsigned)syscall(SYS_TICKS, 0, 0);
        if (t != last) {
            last = t;
            text(0, 3, "PID NAME         SLICES  COUNT", 0x07FF, 0x0000);
            int r = 4;
            for (int i = 0; i < NPROC && r < ROWS - 8; i++) {
                struct ProcInfo p;
                if (!syscall(SYS_PROCINFO, i, (int)&p)) break;
                if (!p.used) continue;
                char line[64]; int k = 0;
                k = snum2(line, k, (unsigned)p.pid); k = sapp(line, k, "   ");
                k = sapp(line, k, p.name);
                int nl = (int)kstrlen(p.name);
                for (int j = nl; j < 12; j++) line[k++] = ' ';
                k = snum2(line, k, p.slices); line[k++] = ' ';
                line[k++] = ' '; k = snum2(line, k, p.count); line[k] = 0;
                text(0, r, line, 0xFFFF, 0x0000);
                r++;
            }
            text(0, ROWS - 7, "1: spawn counter   2: spawn blink   3: spawn crasher", 0xFFE0, 0x0000);
            text(0, ROWS - 6, "K: kill last process                 Q: back", 0xFFE0, 0x0000);
            char fl[80]; int k = 0;
            k = sapp(fl, k, "syscalls="); k = snum2(fl, k, (unsigned)syscall(SYS_STAT, 0, 0));
            k = sapp(fl, k, "  aborts="); k = snum2(fl, k, (unsigned)syscall(SYS_STAT, 1, 0));
            k = sapp(fl, k, "  ticks="); k = snum2(fl, k, (unsigned)syscall(SYS_TICKS, 0, 0));
            fl[k] = 0;
            text(0, ROWS - 4, fl, 0x07FF, 0x0000);
        }
        int k = key_poll(&kin);
        if (k) {
            if (k == 27 || k == 'q' || k == 'Q') return;
            if (k == '1') syscall(SYS_SPAWN, (int)"counter", 0);
            else if (k == '2') syscall(SYS_SPAWN, (int)"blink", 0);
            else if (k == '3') syscall(SYS_SPAWN, (int)"crasher", 0);
            else if (k == 'k' || k == 'K') {
                for (int i = NPROC - 1; i >= 1; i--) {
                    struct ProcInfo p;
                    if (!syscall(SYS_PROCINFO, i, (int)&p)) break;
                    if (p.used) { syscall(SYS_KILL, i, 0); break; }
                }
            }
            last = 0xFFFFFFFFu;
        }
        syscall(SYS_YIELD, 0, 0);
    }
}

/* ======================================================================== */
/*  Desktop event loop                                                      */
/* ======================================================================== */

static void desktop_launch(struct DeskState *d, int i) {
    cursor_hide(d);
    clear_screen();
    apps[i].fn();
    d->need_paint = 1;
    d->cur_x = -1;
}

static void desktop_screen(void) {
    struct DeskState *d = (struct DeskState *)USCRATCH_ADDR;
    struct MouseState mm;
    struct KeyIn kin; kin.state = 0; kin.t0 = 0;

    d->cur_x = -1; d->cur_y = -1;
    d->sel = 0; d->need_paint = 1; d->was_down = 0;
    syscall(SYS_MOUSE, (int)&mm, 0);
    d->mx = mm.x; d->my = mm.y;
    clear_screen();

    for (;;) {
        int k = key_poll(&kin);
        if (k) {
            int sel = d->sel, open = 0, quit = 0;
            if (k == K_LEFT  || k == 'a' || k == 'A') { if (sel % ICOLS > 0) sel--; }
            else if (k == K_RIGHT || k == 'd' || k == 'D') { if (sel % ICOLS < ICOLS - 1) sel++; }
            else if (k == K_UP   || k == 'w' || k == 'W') { if (sel >= ICOLS) sel -= ICOLS; }
            else if (k == K_DOWN || k == 's' || k == 'S') { if (sel + ICOLS < NAPPS) sel += ICOLS; }
            else if (k == '\r' || k == '\n' || k == ' ') open = 1;
            else if (k >= '1' && k < '1' + NAPPS) { sel = k - '1'; open = 1; }
            else if (k == 'q' || k == 'Q' || k == 27) quit = 1;
            if (quit) { console_screen(); return; }
            if (sel != d->sel) { d->sel = sel; d->need_paint = 1; }
            if (open) desktop_launch(d, d->sel);
        }

        syscall(SYS_MOUSE, (int)&mm, 0);
        int moved = (mm.x != d->mx || mm.y != d->my);
        int down = mm.buttons & 1;
        if (moved) {
            d->mx = mm.x; d->my = mm.y;
            int h = hit_icon(mm.x, mm.y);
            if (h >= 0 && h != d->sel) { d->sel = h; d->need_paint = 1; }
            else if (!d->need_paint) { cursor_hide(d); cursor_show(d, mm.x, mm.y); }
        }
        if (down && !d->was_down) {
            int h = hit_icon(mm.x, mm.y);
            if (h >= 0) { d->sel = h; desktop_launch(d, h); }
        }
        d->was_down = down;

        if (d->need_paint) {
            d->cur_x = -1;                       /* full repaint covers the old pointer */
            paint_desktop(d->sel);
            cursor_show(d, mm.x, mm.y);
            d->need_paint = 0;
        }
        syscall(SYS_YIELD, 0, 0);
    }
}

/* ======================================================================== */
/*  Shell                                                                   */
/* ======================================================================== */

static const char *const cmd_names[] = {
    "help", "about", "menu", "desktop", "info", "date", "calc", "clock",
    "ticks", "ls", "cat", "rm", "echo", "ps", "progs", "spawn", "kill",
    "sys", "regs", "gfx", "clear", "cls", "reboot", "mem", 0
};

static void exec_cmd(const char *cmd) {
    if (streq(cmd, "help"))
        print("help about menu desktop info date calc clock ticks ls cat rm echo\r\n"
              "ps progs spawn kill sys regs gfx clear cls mem reboot\r\n");
    else if (streq(cmd, "about")) print("LemonOS Standard " LOS_VER " - experimental ARM hobby OS for QEMU VersatilePB\r\n");
    else if (streq(cmd, "menu")) show_menu();
    else if (streq(cmd, "desktop")) desktop_screen();
    else if (streq(cmd, "info")) sysinfo();
    else if (streq(cmd, "date")) cmd_date();
    else if (starts_with(cmd, "calc ")) calculator(cmd + 5);
    else if (streq(cmd, "clock")) live_clock();
    else if (streq(cmd, "clear")) print("\x1b[2J\x1b[H");
    else if (streq(cmd, "cls")) console_screen();
    else if (streq(cmd, "ls")) ls();
    else if (starts_with(cmd, "cat ")) cat(cmd + 4);
    else if (starts_with(cmd, "rm ")) rm_cmd(cmd + 3);
    else if (starts_with(cmd, "echo ")) echo_cmd(cmd + 5);
    else if (streq(cmd, "echo")) print("\r\n");
    else if (streq(cmd, "ticks")) {
        unsigned t = (unsigned)syscall(SYS_TICKS, 0, 0);
        putdec(t / 10); putch('.'); putdec(t % 10); print(" sec\r\n");
    }
    else if (streq(cmd, "ps")) ps_list();
    else if (streq(cmd, "progs")) {
        for (unsigned i = 0; i < NPROG; i++) { print(programs[i].name); print("\r\n"); }
    }
    else if (starts_with(cmd, "spawn ")) {
        int pid = syscall(SYS_SPAWN, (int)(cmd + 6), 0);
        if (pid < 0) print("cannot spawn (unknown program or process table full)\r\n");
        else { print("started pid "); putdec((unsigned)pid); print("\r\n"); }
    }
    else if (starts_with(cmd, "kill ")) {
        if (syscall(SYS_KILL, (int)uatoi(cmd + 5), 0) < 0) print("no such process\r\n");
        else print("killed\r\n");
    }
    else if (streq(cmd, "sys")) {
        print("syscalls="); putdec((unsigned)syscall(SYS_STAT, 0, 0));
        print(" aborts="); putdec((unsigned)syscall(SYS_STAT, 1, 0)); print("\r\n");
    }
    else if (streq(cmd, "regs")) cmd_regs();
    else if (streq(cmd, "gfx")) { gfx_demo(); print("drawn\r\n"); }
    else if (streq(cmd, "mem")) cmd_mem();
    else if (streq(cmd, "reboot")) { print("rebooting...\r\n"); syscall(SYS_REBOOT, 0, 0); }
    else if (cmd[0]) print("unknown command (try help)\r\n");
}

static void tab_complete(char *cmd, int *plen, int *ppos) {
    int len = *plen;
    for (int i = 0; i < len; i++) if (cmd[i] == ' ') return;   /* only the first word */
    const char *first = 0; int nmatch = 0, common = 0;
    for (int i = 0; cmd_names[i]; i++) {
        if (!starts_with(cmd_names[i], cmd)) continue;
        nmatch++;
        if (!first) { first = cmd_names[i]; common = (int)kstrlen(first); }
        else {
            int j = 0;
            while (j < common && first[j] == cmd_names[i][j]) j++;
            common = j;
        }
    }
    if (nmatch == 0) return;
    if (nmatch == 1) {
        int l = (int)kstrlen(first);
        for (int i = 0; i < l; i++) cmd[i] = first[i];
        cmd[l] = ' '; len = l + 1; cmd[len] = 0;
    } else if (common > len) {
        for (int i = 0; i < common; i++) cmd[i] = first[i];
        len = common; cmd[len] = 0;
    } else {
        print("\r\n");
        for (int i = 0; cmd_names[i]; i++)
            if (starts_with(cmd_names[i], cmd)) { print(cmd_names[i]); print("  "); }
        print("\r\n");
    }
    *plen = len; *ppos = len;
    cmd[len] = 0;
    redraw(cmd, len, len);
}

void shell(void) {
    char cmd[64]; int len = 0, pos = 0;
    char hist[8][64]; int hlen[8]; int htotal = 0, hsel = -1;
    struct KeyIn kin; kin.state = 0; kin.t0 = 0;

    print("\r\nLemonOS Standard " LOS_VER "\r\nType help for commands, desktop for the home screen.\r\n> ");
    for (;;) {
        int k = key_get(&kin);
        if (k == K_UP) {
            int avail = htotal < 8 ? htotal : 8;
            if (hsel + 1 < avail) {
                hsel++;
                int idx = (htotal - 1 - hsel) % 8;
                len = hlen[idx];
                for (int i = 0; i < len; i++) cmd[i] = hist[idx][i];
                pos = len; redraw(cmd, len, pos);
            }
            continue;
        }
        if (k == K_DOWN) {
            if (hsel > 0) {
                hsel--;
                int idx = (htotal - 1 - hsel) % 8;
                len = hlen[idx];
                for (int i = 0; i < len; i++) cmd[i] = hist[idx][i];
                pos = len;
            } else { hsel = -1; len = 0; pos = 0; }
            redraw(cmd, len, pos);
            continue;
        }
        if (k == K_LEFT) { if (pos > 0) { pos--; move_to(2 + pos); } continue; }
        if (k == K_RIGHT) { if (pos < len) { pos++; move_to(2 + pos); } continue; }
        if (k == K_DEL) { continue; }
        if (k == '\r' || k == '\n') {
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
        if (k == 127 || k == 8) {
            if (pos > 0) {
                for (int i = pos - 1; i < len - 1; i++) cmd[i] = cmd[i + 1];
                len--; pos--; redraw(cmd, len, pos);
            }
            continue;
        }
        if (k == '\t') { tab_complete(cmd, &len, &pos); continue; }
        if (k == 12) {                              /* Ctrl+L */
            console_screen();
            print("\r> "); if (len) syscall(SYS_WRITE, (int)cmd, len);
            pos = len;
            continue;
        }
        if (k >= 32 && k < 127 && len < 40) {
            for (int i = len; i > pos; i--) cmd[i] = cmd[i - 1];
            cmd[pos] = (char)k; len++; pos++;
            redraw(cmd, len, pos);
        }
    }
}
