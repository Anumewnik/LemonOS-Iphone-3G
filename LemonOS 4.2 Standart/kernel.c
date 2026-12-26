#include "los.h"

volatile unsigned int ticks = 0, syscalls = 0, aborts = 0;

/* ====================================================================== */
/*  Small string helpers                                                  */
/* ====================================================================== */

unsigned kstrlen(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
int kstreq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
void kstrncpy(char *d, const char *s, unsigned max) {
    unsigned i = 0;
    if (max == 0) return;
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
static int s2d(char *d, int k, unsigned n) {    /* zero padded 2 digits */
    d[k++] = (char)('0' + (n / 10) % 10);
    d[k++] = (char)('0' + n % 10);
    return k;
}

void kputc(char c) {
    while (UART0_FR & (1 << 5)) {}
    UART0_DR = (unsigned char)c; scr_putc(c);
}
void kprint(const char *s) { while (*s) kputc(*s++); }
void kputdec(unsigned n) {
    char b[12]; int i = 0;
    do { b[i++] = '0' + n % 10; n /= 10; } while (n);
    while (i) kputc(b[--i]);
}
void kputhex(unsigned n) {
    kprint("0x");
    for (int i = 28; i >= 0; i -= 4) {
        unsigned d = (n >> i) & 15;
        kputc(d < 10 ? '0' + d : 'A' + d - 10);
    }
}

/* UART only (no screen output) — used for the boot log. */
void uart_puts(const char *s) {
    while (*s) {
        while (UART0_FR & (1 << 5)) {}
        UART0_DR = (unsigned char)*s++;
    }
}

/* ====================================================================== */
/*  Date / time helpers (pure functions, callable from user space)        */
/* ====================================================================== */

/* Convert a unix timestamp to civil date/time for the given UTC offset.  */
void los_civil(unsigned epoch, int tz, int *py, int *pmo, int *pd,
               int *ph, int *pmi, int *ps) {
    unsigned t = epoch + (unsigned)tz;
    unsigned days = t / 86400u, sod = t % 86400u;
    *ph = (int)(sod / 3600u); *pmi = (int)((sod / 60u) % 60u); *ps = (int)(sod % 60u);
    int z = (int)days + 719468;
    int era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    int y = (int)yoe + era * 400;
    unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    unsigned mp = (5u * doy + 2u) / 153u;
    unsigned d = doy - (153u * mp + 2u) / 5u + 1u;
    unsigned m = mp < 10u ? mp + 3u : mp - 9u;
    *py = y + (m <= 2u); *pmo = (int)m; *pd = (int)d;
}
int los_wday(unsigned epoch, int tz) {          /* 0 = Sunday */
    unsigned days = (epoch + (unsigned)tz) / 86400u;
    return (int)((days + 4u) % 7u);             /* 1970-01-01 = Thursday */
}

/* ====================================================================== */
/*  Processes                                                             */
/* ====================================================================== */

static struct { int used; int pid; char name[16]; unsigned int *sp; unsigned slices; } proc[NPROC];
static unsigned int irqstk[NPROC][256] __attribute__((aligned(8)));
static int cur = 0;

static unsigned int *make_task(int slot, unsigned int usr_top, prog_fn fn) {
    unsigned int *p = &irqstk[slot][256];
    *(--p) = (unsigned int)fn;
    for (int i = 0; i < 13; i++) *(--p) = 0;
    *(--p) = 0;                 /* r1 */
    *(--p) = 0x10;              /* spsr: user mode, IRQ enabled */
    *(--p) = 0;                 /* user lr */
    *(--p) = usr_top;           /* user sp */
    return p;
}
static int next_used(int from) {
    int n = from;
    for (int i = 0; i < NPROC; i++) { n = (n + 1) % NPROC; if (proc[n].used) return n; }
    return 0;
}
int proc_count(void) { int c = 0; for (int i = 0; i < NPROC; i++) if (proc[i].used) c++; return c; }
int proc_spawn(const char *name, prog_fn fn) {
    for (int i = 1; i < NPROC; i++) {
        if (proc[i].used) continue;
        proc[i].used = 1; proc[i].pid = i; proc[i].slices = 0;
        kstrncpy(proc[i].name, name, 16);
        proc[i].sp = make_task(i, USTK_TOP(i), fn);
        PCNT(i) = 0;
        return i;
    }
    return -1;
}
int proc_kill(int pid) {
    if (pid <= 0 || pid >= NPROC || !proc[pid].used) return -1;
    proc[pid].used = 0;
    return 0;
}
int proc_info(int i, struct ProcInfo *p) {
    if (i < 0 || i >= NPROC) return 0;
    p->pid = i; p->used = proc[i].used;
    kstrncpy(p->name, proc[i].name, 16);
    p->count = PCNT(i);
    p->slices = proc[i].slices;
    return 1;
}
void tasks_init(void) {
    for (int i = 0; i < NPROC; i++) { proc[i].used = 0; proc[i].sp = 0; proc[i].name[0] = 0; proc[i].slices = 0; }
    proc[0].used = 1; proc[0].pid = 0;
    kstrncpy(proc[0].name, "shell", 16);
    PCNT(0) = 0;
    /* Give the shell a fresh context right away: if a timer IRQ is already
     * pending when enter_user enables interrupts, the scheduler simply
     * "resumes" this context and the shell still starts at its entry. */
    proc[0].sp = make_task(0, USTK_TOP(0), shell);
    cur = 0;
}

/* ====================================================================== */
/*  Input: UART + PL050 keyboard + PL050 mouse (polled from the timer IRQ) */
/* ====================================================================== */

#define INQ 128
static unsigned char inq[INQ];
static volatile int inq_h = 0, inq_t = 0;

static void inq_put(unsigned char c) {
    int n = (inq_h + 1) % INQ;
    if (n != inq_t) { inq[inq_h] = c; inq_h = n; }
}
static void inq_seq(const char *s) { while (*s) inq_put((unsigned char)*s++); }
static int inq_get(void) {
    if (inq_t == inq_h) return -1;
    int c = inq[inq_t];
    inq_t = (inq_t + 1) % INQ;
    return c;
}

static void uart_poll(void) {
    while (!(UART0_FR & (1 << 4))) inq_put((unsigned char)(UART0_DR & 0xFF));
}

/* -- PS/2 keyboard, scan code set 2 (US layout) -- */
static const signed char kbd_plain[128] = {
    /* 0x00 */ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '\t', '`', 0,
    /* 0x10 */ 0, 0, 0, 0, 0, 'q', '1', 0, 0, 0, 'z', 's', 'a', 'w', '2', 0,
    /* 0x20 */ 0, 'c', 'x', 'd', 'e', '4', '3', 0, 0, ' ', 'v', 'f', 't', 'r', '5', 0,
    /* 0x30 */ 0, 'n', 'b', 'h', 'g', 'y', '6', 0, 0, 0, 'm', 'j', 'u', '7', '8', 0,
    /* 0x40 */ 0, ',', 'k', 'i', 'o', '0', '9', 0, 0, '.', '/', 'l', ';', 'p', '-', 0,
    /* 0x50 */ 0, 0, '\'', 0, '[', '=', 0, 0, 0, 0, 0, ']', 0, '\\', 0, 0,
    /* 0x60 */ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    /* 0x70 */ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static const signed char kbd_shift[128] = {
    /* 0x00 */ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '\t', '~', 0,
    /* 0x10 */ 0, 0, 0, 0, 0, 'Q', '!', 0, 0, 0, 'Z', 'S', 'A', 'W', '@', 0,
    /* 0x20 */ 0, 'C', 'X', 'D', 'E', '$', '#', 0, 0, ' ', 'V', 'F', 'T', 'R', '%', 0,
    /* 0x30 */ 0, 'N', 'B', 'H', 'G', 'Y', '^', 0, 0, 0, 'M', 'J', 'U', '&', '*', 0,
    /* 0x40 */ 0, '<', 'K', 'I', 'O', ')', '(', 0, 0, '>', '?', 'L', ':', 'P', '_', 0,
    /* 0x50 */ 0, 0, '"', 0, '{', '+', 0, 0, 0, 0, 0, '}', 0, '|', 0, 0,
    /* 0x60 */ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    /* 0x70 */ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

static int kbd_ext = 0, kbd_brk = 0, kbd_shift_on = 0;
static void kbd_feed(unsigned char b) {
    if (b == 0xE0) { kbd_ext = 1; return; }
    if (b == 0xF0) { kbd_brk = 1; return; }
    if (b == 0xE1) { kbd_ext = 2; return; }         /* Pause: skip its long tail */
    int code = b & 0x7F, ext = kbd_ext, brk = kbd_brk;
    kbd_ext = 0; kbd_brk = 0;
    if (ext == 2) return;
    if (ext) {
        if (!brk) {
            if (code == 0x6B) inq_seq("\x1b[D");
            else if (code == 0x74) inq_seq("\x1b[C");
            else if (code == 0x75) inq_seq("\x1b[A");
            else if (code == 0x72) inq_seq("\x1b[B");
            else if (code == 0x71) inq_seq("\x1b[3~");
            else if (code == 0x5A) inq_put('\r');
            else if (code == 0x4A) inq_put('/');
        }
        return;
    }
    if (code == 0x12 || code == 0x59) { kbd_shift_on = !brk; return; }
    if (brk) return;
    char ch = kbd_shift_on ? kbd_shift[code] : kbd_plain[code];
    if (ch) { inq_put((unsigned char)ch); return; }
    if (code == 0x76) inq_put(27);                  /* Esc */
    else if (code == 0x66) inq_put(127);            /* Backspace */
    else if (code == 0x5A) inq_put('\r');           /* Enter */
}

/* -- PS/2 mouse (3 byte packets) -- */
static unsigned char ms_pkt[3];
static int ms_n = 0;
static int mouse_x = 320, mouse_y = 240, mouse_b = 0;

static void mouse_feed(unsigned char b) {
    if (ms_n == 0 && !(b & 0x08)) return;           /* wait for sync bit */
    ms_pkt[ms_n++] = b;
    if (ms_n == 3) {
        int dx = (int)ms_pkt[1] - ((ms_pkt[0] & 0x10) ? 256 : 0);
        int dy = (int)ms_pkt[2] - ((ms_pkt[0] & 0x20) ? 256 : 0);
        mouse_x += dx; mouse_y -= dy;               /* PS/2 y axis points up */
        if (mouse_x < 0) mouse_x = 0;
        if (mouse_x > FB_W - 1) mouse_x = FB_W - 1;
        if (mouse_y < 0) mouse_y = 0;
        if (mouse_y > FB_H - 1) mouse_y = FB_H - 1;
        mouse_b = ms_pkt[0] & 7;
        ms_n = 0;
    }
}

static void input_poll(void) {
    uart_poll();
    while (KMI0_STAT & 0x10) kbd_feed((unsigned char)(KMI0_DATA & 0xFF));
    while (KMI1_STAT & 0x10) mouse_feed((unsigned char)(KMI1_DATA & 0xFF));
}

static void input_init(void) {
    KMI0_CR = 0x10;                                  /* receiver enabled */
    KMI1_CR = 0x10;
    while (KMI1_STAT & 0x10) (void)KMI1_DATA;
    KMI1_DATA = 0xF4;                                /* PS/2 mouse: enable reporting */
    for (volatile int i = 0; i < 20000; i++) {}
    while (KMI1_STAT & 0x10) (void)KMI1_DATA;        /* drop the ACK */
    while (KMI0_STAT & 0x10) (void)KMI0_DATA;
}

/* ====================================================================== */
/*  RTC (PL031) + timers                                                  */
/* ====================================================================== */

static unsigned rtc_epoch(void) { return RTC_DR; }

static void rtc_init(void) {
    RTC_LR = RTC_DR;
    RTC_CR = 1;
}

static void timer_init(void) {
    T0_CTRL = 0; T0_LOAD = 100000; T0_INTCLR = 1;
    T0_CTRL = 0xE2;                      /* enable + periodic + irq + 32 bit */
    T2_CTRL = 0; T2_LOAD = 0xFFFFFFFF;
    T2_CTRL = 0xC2;                      /* free running 1 MHz counter */
    VIC_INTENABLE = (1 << 4) | (1 << 1);
}

/* ====================================================================== */
/*  Status bar (top 16 pixels, redrawn once a second)                     */
/* ====================================================================== */

static void status_draw(void) {
    char line[80]; int k = 0;
    fb_rect(0, 0, FB_W, CH, 0x001F);
    k = sputs(line, k, "LemonOS " LOS_VER "  ");
    unsigned t = rtc_epoch();
    if (t) {
        unsigned sod = (t + (unsigned)LOS_TZ) % 86400u;
        k = s2d(line, k, sod / 3600u); line[k++] = ':';
        k = s2d(line, k, (sod / 60u) % 60u); line[k++] = ':';
        k = s2d(line, k, sod % 60u);
        k = sputs(line, k, "  ");
    }
    k = sputs(line, k, "up ");
    k = snum(line, k, ticks / 10); k = sputs(line, k, ".");
    k = snum(line, k, ticks % 10); k = sputs(line, k, "s  p ");
    k = snum(line, k, (unsigned)proc_count());
    k = sputs(line, k, "  sys ");
    k = snum(line, k, syscalls);
    line[k] = 0;
    for (int i = 0; line[i] && i < COLS; i++) scr_glyph_c(i, 0, line[i], 0xFFFF, 0x001F);
}

/* ====================================================================== */
/*  Syscalls                                                              */
/* ====================================================================== */

static int proc_exit(void) {
    if (cur == 0) return -1;             /* the shell itself cannot exit */
    proc[cur].used = 0;
    VIC_SOFTINT = (1 << 1);
    for (;;) { }
}

int c_syscall(int num, int a, int b) {
    switch (num) {   /* polling / read-only calls are not counted */
    case SYS_YIELD: case SYS_GETC: case SYS_MOUSE: case SYS_UTIME:
    case SYS_TICKS: case SYS_RTC: case SYS_STAT: case SYS_PROCINFO:
    case SYS_DIRENT: case SYS_SIZE: case SYS_CPUREG:
        break;
    default:
        syscalls++;
    }
    switch (num) {
    case SYS_PUTC:
        while (UART0_FR & (1 << 5)) {}
        UART0_DR = (unsigned char)a; scr_putc((char)a); return 0;
    case SYS_GETC: return inq_get();
    case SYS_YIELD: VIC_SOFTINT = (1 << 1); return 0;
    case SYS_TICKS: return (int)ticks;
    case SYS_OPEN: return fs_open((const char *)a);
    case SYS_READ: return fs_read(a, (char *)b);
    case SYS_CLOSE: fs_close(a); return 0;
    case SYS_WRITE: {
        const char *buf = (const char *)a; unsigned len = (unsigned)b;
        for (unsigned i = 0; i < len; i++) {
            while (UART0_FR & (1 << 5)) {}
            UART0_DR = (unsigned char)buf[i]; scr_putc(buf[i]);
        }
        return (int)len;
    }
    case SYS_DIRENT: {
        int s = fs_nth(a); if (s < 0) return 0;
        kstrncpy((char *)b, fs_name(s), 32); return 1;
    }
    case SYS_CPUREG: {
        unsigned v = 0;
        if (a == 0) __asm__ volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(v));
        if (a == 1) __asm__ volatile("mrc p15, 0, %0, c3, c0, 0" : "=r"(v));
        if (a == 2) __asm__ volatile("mrc p15, 0, %0, c2, c0, 0" : "=r"(v));
        return (int)v;
    }
    case SYS_STAT:
        if (a == 0) return (int)syscalls;
        if (a == 1) return (int)aborts;
        return (int)ticks;
    case SYS_RECT: {
        const struct GfxReq *r = (const struct GfxReq *)a;
        fb_rect(r->x, r->y, r->w, r->h, r->color); return 0;
    }
    case SYS_CLEARSCR:
        fb_clear_console(); scr_home(); scr_cursor(a ? 0 : 1);
        status_draw();
        return 0;
    case SYS_CREATE: return fs_create((const char *)a);
    case SYS_APPEND: {
        const struct IoReq *r = (const struct IoReq *)a;
        return fs_append(r->fd, r->buf, r->len);
    }
    case SYS_REMOVE: return fs_remove((const char *)a);
    case SYS_SIZE: { int s = fs_nth(a); return s < 0 ? -1 : (int)fs_size(s); }
    case SYS_SPAWN: {
        prog_fn fn = prog_lookup((const char *)a);
        if (!fn) return -1;
        return proc_spawn((const char *)a, fn);
    }
    case SYS_PROCINFO: return proc_info(a, (struct ProcInfo *)b);
    case SYS_GETPID: return cur;
    case SYS_KILL:
        if (proc_kill(a) < 0) return -1;
        if (a == cur) VIC_SOFTINT = (1 << 1);
        return 0;
    case SYS_TEXT: {
        const struct TextReq *t = (const struct TextReq *)a;
        int c = t->col;
        for (const char *p = t->s; *p; p++) {
            if (c >= COLS) break;
            scr_glyph_c(c, t->row, *p, (unsigned short)t->fg, (unsigned short)t->bg);
            c++;
        }
        return 0;
    }
    case SYS_RTC: return (int)rtc_epoch();
    case SYS_MOUSE: {
        struct MouseState *m = (struct MouseState *)a;
        m->x = mouse_x; m->y = mouse_y; m->buttons = mouse_b;
        return 0;
    }
    case SYS_EXIT: return proc_exit();
    case SYS_UTIME: return (int)T2_VALUE;
    case SYS_BIGTEXT: {
        const struct BigText *t = (const struct BigText *)a;
        scr_text_px(t->x, t->y, t->scale, t->s, t->fg, t->bg);
        return 0;
    }
    case SYS_FBGRAB: {
        const struct Blit *bl = (const struct Blit *)a;
        fb_grab(bl->x, bl->y, bl->w, bl->h, bl->buf);
        return 0;
    }
    case SYS_FBBLIT: {
        const struct Blit *bl = (const struct Blit *)a;
        fb_blit(bl->x, bl->y, bl->w, bl->h, bl->buf);
        return 0;
    }
    case SYS_REBOOT:
        WDOG_LOAD = 0x100000;            /* ~1 s (SP805 @ 1 MHz) */
        WDOG_CTRL = 3;                   /* enable + reset */
        for (;;) { }
    }
    return -1;
}

/* ====================================================================== */
/*  IRQ handler: timer tick, input polling, round-robin scheduling        */
/* ====================================================================== */

static unsigned last_status = 0;

unsigned int *c_irq_handler(unsigned int *ctx) {
    unsigned st = VIC_IRQSTATUS;
    if (st & (1 << 4)) {
        if (T0_MIS & 1) { T0_INTCLR = 1; ticks++; proc[cur].slices++; }
    }
    if (st & (1 << 1)) VIC_SOFTINTCLR = (1 << 1);
    VIC_VECTADDR = 0;

    input_poll();

    proc[cur].sp = ctx;
    cur = next_used(cur);
    if (ticks - last_status >= 10) { last_status = ticks; status_draw(); }
    return proc[cur].sp;
}

/* ====================================================================== */
/*  MMU                                                                   */
/* ====================================================================== */

static unsigned int pt[4096] __attribute__((aligned(16384)));

static void mmu_init(void) {
    for (int i = 0; i < 128; i++) pt[i] = (i << 20) | 0xC0E;   /* 0..128 MB: cached, full access */
    pt[0]     = (0u << 20)     | 0x82E;   /* kernel image: user read-only */
    pt[1]     = (1u << 20)     | 0x82E;
    pt[2]     = (2u << 20)     | 0x82E;
    pt[3]     = (3u << 20)     | 0xC0E;   /* shared process workspace (stacks, counters, scratch) */
    pt[4]     = (4u << 20)     | 0x42E;   /* supervisor only */
    pt[5]     = (5u << 20)     | 0x426;   /* framebuffer: uncached, supervisor only */
    pt[0x100] = (0x100u << 20) | 0x426;   /* KMI0/KMI1/SIC */
    pt[0x101] = (0x101u << 20) | 0x426;   /* UART, VIC, timers, RTC, LCD */
    pt[0x200] = (0x002u << 20) | 0xC0E;   /* legacy alias window */
    mmu_enable((unsigned int)pt);
}

static unsigned read_dfsr(void) { unsigned v; __asm__ volatile("mrc p15, 0, %0, c5, c0, 0" : "=r"(v)); return v; }
static unsigned read_dfar(void) { unsigned v; __asm__ volatile("mrc p15, 0, %0, c6, c0, 0" : "=r"(v)); return v; }

/* Kill the faulting process and resume whatever is left (or a fresh shell). */
static void fault_recover(void) {
    if (cur == 0) {
        kprint("shell fault - restarting shell\r\n");
        proc[0].sp = make_task(0, USTK_TOP(0), shell);
        enter_user(USTK_TOP(0), (unsigned int)shell);
    }
    proc[cur].used = 0;
    kprint("killed pid "); kputdec(cur); kprint("\r\n");
    int n = next_used(cur);
    cur = n;
    if (proc[n].sp) resume_ctx((unsigned int)proc[n].sp);
    enter_user(USTK_TOP(0), (unsigned int)shell);
}

void c_data_abort(unsigned addr) {
    unsigned dfsr = read_dfsr(), dfar = read_dfar();
    aborts++;
    kprint("\r\n\r\n*** DATA ABORT ***\r\n");
    kprint("fault address = "); kputhex(dfar); kprint("\r\n");
    kprint("status (DFSR) = "); kputhex(dfsr); kprint("\r\n");
    kprint("instruction   = "); kputhex(addr); kprint("\r\n");
    fault_recover();
}

void c_undef(unsigned addr) {
    aborts++;
    kprint("\r\n\r\n*** UNDEFINED INSTRUCTION ***\r\n");
    kprint("instruction   = "); kputhex(addr); kprint("\r\n");
    fault_recover();
}

/* ====================================================================== */
/*  Boot splash + boot log                                                */
/* ====================================================================== */

static void boot_log(void) {
    int y, mo, d, h, mi, s;
    uart_puts("\r\nLemonOS Standard " LOS_VER " (ARM1176, QEMU VersatilePB)\r\n");
    uart_puts("mmu: identity map, fb @ 0x500000, kernel @ 0x10000\r\n");
    unsigned t = rtc_epoch();
    if (t) {
        char nb[24]; int k = 0;
        los_civil(t, 0, &y, &mo, &d, &h, &mi, &s);
        k = snum(nb, k, (unsigned)y); nb[k++] = '-';
        if (mo < 10) nb[k++] = '0';
        k = snum(nb, k, (unsigned)mo); nb[k++] = '-';
        if (d < 10) nb[k++] = '0';
        k = snum(nb, k, (unsigned)d); nb[k++] = ' ';
        if (h < 10) nb[k++] = '0';
        k = snum(nb, k, (unsigned)h); nb[k++] = ':';
        if (mi < 10) nb[k++] = '0';
        k = snum(nb, k, (unsigned)mi); nb[k] = 0;
        uart_puts("rtc: "); uart_puts(nb); uart_puts(" UTC\r\n");
    }
    uart_puts("input: UART0 + PL050 keyboard + PL050 mouse\r\n");
    uart_puts("boot: ok, starting shell\r\n");
}

static void splash(void) {
    scr_text_px(194, 140, 6, "LEMONOS", 0xF800, 0x0000);
    scr_text_px(248, 212, 2, "STANDARD " LOS_VER, 0xFFFF, 0x0000);
    scr_text_px(128, 250, 1, "experimental ARM operating system", 0x7BEF, 0x0000);
    scr_text_px(200, 404, 1, "press any key to skip", 0x4208, 0x0000);

    fb_rect(198, 314, 244, 12, 0x7BEF);
    fb_rect(200, 316, 240, 8, 0x0000);

    unsigned start = T2_VALUE, total = 900000u;    /* ~0.9 s */
    for (;;) {
        unsigned el = start - T2_VALUE;
        int p = (int)(el / (total / 100u));
        if (p > 100) p = 100;
        fb_rect(200, 316, p * 240 / 100, 8, 0x07E0);
        if (p >= 100) break;
        if (!(UART0_FR & (1 << 4))) { (void)UART0_DR; break; }
    }
}

/* ====================================================================== */
/*  Kernel entry                                                          */
/* ====================================================================== */

void kmain(void) {
    mmu_init();
    fs_init();
    tasks_init();
    timer_init();
    input_init();
    rtc_init();
    fb_init();
    fb_clear(0);
    boot_log();
    splash();
    fb_clear(0);
    scr_home();
    scr_cursor(1);
    status_draw();
    T0_INTCLR = 1;                    /* drop any timer IRQ raised while booting */
    VIC_SOFTINTCLR = (1 << 1);
    enter_user(USTK_TOP(0), (unsigned int)shell);
}
