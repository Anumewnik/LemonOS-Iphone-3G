#ifndef LOS_H
#define LOS_H

/* ------------------------------------------------------------------------
 * LemonOS Standard 4.2  —  shared kernel / user-space definitions
 * ------------------------------------------------------------------------ */

#define LOS_VER "4.2"
#define LOS_TZ  (8 * 3600)          /* local time zone shown in UI: UTC+8 */

/* ---------------- Versatile/PB (QEMU) device registers ------------------ */

#define UART0_DR (*(volatile unsigned int *)0x101f1000)
#define UART0_FR (*(volatile unsigned int *)0x101f1018)

#define VIC_IRQSTATUS   (*(volatile unsigned int *)0x10140000)
#define VIC_INTENABLE   (*(volatile unsigned int *)0x10140010)
#define VIC_SOFTINT     (*(volatile unsigned int *)0x10140018)
#define VIC_SOFTINTCLR  (*(volatile unsigned int *)0x1014001C)
#define VIC_VECTADDR    (*(volatile unsigned int *)0x10140030)

#define T0_LOAD   (*(volatile unsigned int *)0x101e2000)
#define T0_CTRL   (*(volatile unsigned int *)0x101e2008)
#define T0_INTCLR (*(volatile unsigned int *)0x101e200c)
#define T0_MIS    (*(volatile unsigned int *)0x101e2014)

/* Free-running microsecond counter (second SP804 timer). */
#define T2_LOAD   (*(volatile unsigned int *)0x101e3000)
#define T2_VALUE  (*(volatile unsigned int *)0x101e3004)
#define T2_CTRL   (*(volatile unsigned int *)0x101e3008)

#define WDOG_LOAD (*(volatile unsigned int *)0x101e1000)
#define WDOG_CTRL (*(volatile unsigned int *)0x101e1008)

#define RTC_DR    (*(volatile unsigned int *)0x101e8000)   /* PL031 data */
#define RTC_LR    (*(volatile unsigned int *)0x101e8008)
#define RTC_CR    (*(volatile unsigned int *)0x101e800c)

#define KMI0_CR   (*(volatile unsigned int *)0x10006000)   /* PL050 keyboard */
#define KMI0_STAT (*(volatile unsigned int *)0x10006004)
#define KMI0_DATA (*(volatile unsigned int *)0x10006008)
#define KMI1_CR   (*(volatile unsigned int *)0x10007000)   /* PL050 mouse */
#define KMI1_STAT (*(volatile unsigned int *)0x10007004)
#define KMI1_DATA (*(volatile unsigned int *)0x10007008)

#define LCD_TIM0   (*(volatile unsigned int *)0x10120000)
#define LCD_TIM1   (*(volatile unsigned int *)0x10120004)
#define LCD_TIM2   (*(volatile unsigned int *)0x10120008)
#define LCD_UPBASE (*(volatile unsigned int *)0x10120010)
#define LCD_CTRL   (*(volatile unsigned int *)0x10120018)

/* ------------------------------- Screen -------------------------------- */

#define FB_ADDR 0x00500000u
#define FB_W 640
#define FB_H 480
#define SC 2
#define CW 12
#define CH 16
#define COLS (FB_W / CW)
#define ROWS (FB_H / CH)

/* ----------------------------- Processes ------------------------------- */

#define NPROC 8
#define USTK_SIZE 0x2000u
#define USTK_TOP(i) (0x310000u + ((i) + 1) * USTK_SIZE)
#define PCNT(p) (*(volatile unsigned int *)(0x00308000u + (p) * 4u))

/* Free user-writable scratch memory (28 KiB) for big local buffers. */
#define USCRATCH_ADDR 0x00309000u
#define USCRATCH_SIZE 0x00007000u

/* ----------------------------- RAM disk -------------------------------- */

#define NFILE 12
#define NAMELEN 32
#define DATALEN 1024
#define NFD 8

/* --------------------------- Syscall numbers --------------------------- */

#define SYS_PUTC      0   /* (char)                      -> 0              */
#define SYS_GETC      1   /* ()                          -> char | -1     */
#define SYS_YIELD     2   /* ()                          -> 0              */
#define SYS_TICKS     3   /* ()                          -> 100ms ticks    */
#define SYS_OPEN      4   /* (name)                      -> fd | -1       */
#define SYS_READ      5   /* (fd, buf)                   -> n (<= 64)     */
#define SYS_CLOSE     6   /* (fd)                        -> 0              */
#define SYS_WRITE     7   /* (buf, len)                  -> len           */
#define SYS_DIRENT    8   /* (n, namebuf)                -> 1 | 0         */
#define SYS_CPUREG    9   /* (0 SCTLR, 1 DACR, 2 TTBR0)  -> value          */
#define SYS_STAT      10  /* (0 syscalls, 1 aborts, 2 ticks)               */
#define SYS_RECT      11  /* (GfxReq *)                  -> 0              */
#define SYS_CLEARSCR  12  /* (cursor: 0 on, 1 off)       -> 0              */
#define SYS_CREATE    13  /* (name)                      -> fd | -1       */
#define SYS_APPEND    14  /* (IoReq *)                   -> written       */
#define SYS_REMOVE    15  /* (name)                      -> 0/-1/-2       */
#define SYS_SIZE      16  /* (n)                         -> bytes | -1    */
#define SYS_SPAWN     17  /* (name)                      -> pid | -1      */
#define SYS_PROCINFO  18  /* (i, ProcInfo *)             -> 1 | 0         */
#define SYS_GETPID    19  /* ()                          -> pid           */
#define SYS_KILL      20  /* (pid)                       -> 0 | -1        */
#define SYS_TEXT      21  /* (TextReq *)                 -> 0              */
#define SYS_RTC       22  /* ()                          -> unix epoch    */
#define SYS_MOUSE     23  /* (MouseState *)              -> 0              */
#define SYS_EXIT      24  /* ()                          (does not return) */
#define SYS_UTIME     25  /* ()                          -> microseconds  */
#define SYS_BIGTEXT   26  /* (BigText *)                 -> 0              */
#define SYS_FBGRAB    27  /* (Blit *)  framebuffer -> buf                  */
#define SYS_FBBLIT    28  /* (Blit *)  buf -> framebuffer                  */
#define SYS_REBOOT    29  /* ()  watchdog reset                            */

/* ------------------------------ Structs -------------------------------- */

struct GfxReq   { int x, y, w, h; unsigned color; };
struct IoReq    { int fd; const char *buf; int len; };
struct ProcInfo { int pid; int used; char name[16]; unsigned count; unsigned slices; };
struct TextReq  { int col, row; const char *s; unsigned fg, bg; };
struct BigText  { int x, y, scale; const char *s; unsigned fg, bg; }; /* bg bit31 = transparent */
struct Blit     { int x, y, w, h; unsigned short *buf; };
struct MouseState { int x, y, buttons; };  /* buttons: bit0 left, bit1 right */

typedef void (*prog_fn)(void);

extern volatile unsigned int ticks, syscalls, aborts;

int  syscall(int num, int a, int b);
void enter_user(unsigned int sp, unsigned int fn);
void resume_ctx(unsigned int ctx);
void mmu_enable(unsigned int pt);

unsigned kstrlen(const char *s);
int  kstreq(const char *a, const char *b);
void kstrncpy(char *d, const char *s, unsigned max);

void kputc(char c);
void kprint(const char *s);
void kputdec(unsigned n);
void kputhex(unsigned n);
void uart_puts(const char *s);

/* date helpers: pure functions, safe to call from user space */
void los_civil(unsigned epoch, int tz, int *y, int *mo, int *d,
               int *h, int *mi, int *s);
int  los_wday(unsigned epoch, int tz);      /* 0 = Sunday */

void fb_init(void);
void fb_clear(unsigned color);
void fb_clear_console(void);
void fb_rect(int x, int y, int w, int h, unsigned color);
void fb_blit(int x, int y, int w, int h, const unsigned short *src);
void fb_grab(int x, int y, int w, int h, unsigned short *dst);
void scr_putc(char c);
void scr_glyph_c(int col, int row, char c, unsigned short fg, unsigned short bg);
void scr_text_px(int x, int y, int scale, const char *s, unsigned fg, unsigned bg);
void scr_cursor(int on);
void scr_home(void);

void fs_init(void);
int  fs_nth(int n);
const char *fs_name(int slot);
unsigned fs_size(int slot);
int  fs_open(const char *name);
int  fs_read(int fd, char *buf);
void fs_close(int fd);
int  fs_create(const char *name);
int  fs_append(int fd, const char *buf, int len);
int  fs_remove(const char *name);

void tasks_init(void);
int  proc_count(void);
int  proc_spawn(const char *name, prog_fn fn);
int  proc_kill(int pid);
int  proc_info(int i, struct ProcInfo *p);

void  shell(void);
prog_fn prog_lookup(const char *name);

#endif
