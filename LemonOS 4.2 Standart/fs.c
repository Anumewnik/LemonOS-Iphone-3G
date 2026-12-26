#include "los.h"

static struct { char name[NAMELEN]; char data[DATALEN]; unsigned len; int used; } files[NFILE];
static int file_ro[NFILE];                 /* system files are read-only */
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
void fs_init(void) {
    for (int i = 0; i < NFILE; i++) { files[i].used = 0; files[i].len = 0; file_ro[i] = 0; }
    for (int i = 0; i < NFD; i++) { fd_file[i] = -1; fd_pos[i] = 0; fd_wr[i] = 0; }
    fs_put(0, "readme.txt",
        "Welcome to LemonOS Standard " LOS_VER "!\r\n"
        "\r\n"
        "This is a small experimental operating system for ARM\r\n"
        "written in C and ARM assembly.  It runs on QEMU VersatilePB\r\n"
        "(ARM1176).\r\n"
        "\r\n"
        "Try:  help, desktop, ls, cat readme.txt, calc 2 + 2\r\n");
    fs_put(1, "about.txt",
        "LemonOS Standard " LOS_VER " - experimental ARM hobby OS\r\n"
        "Boot: start.S + kernel.c  UI: screen.c + apps.c  Files: fs.c\r\n");
    fs_put(2, "todo.txt",
        "1) native iPhone 3G hardware support  2) persistent storage\r\n"
        "3) touch input  4) per-process address spaces\r\n");
    fs_put(3, "hello.txt",
        "This file is writable. Try:  echo hi > hello.txt\r\n"
        "Or open it in the NOTES app from the desktop.\r\n");
    file_ro[0] = file_ro[1] = file_ro[2] = 1;   /* hello.txt stays editable */
}
int fs_nth(int n) {
    int k = 0;
    for (int i = 0; i < NFILE; i++) {
        if (!files[i].used) continue;
        if (k == n) return i;
        k++;
    }
    return -1;
}
const char *fs_name(int slot) { return files[slot].name; }
unsigned fs_size(int slot) { return files[slot].len; }

int fs_open(const char *name) {
    int slot = fs_find(name);
    if (slot < 0) return -1;
    for (int f = 0; f < NFD; f++)
        if (fd_file[f] < 0) { fd_file[f] = slot; fd_pos[f] = 0; fd_wr[f] = 0; return f; }
    return -1;
}
int fs_read(int fd, char *buf) {
    if (fd < 0 || fd >= NFD || fd_file[fd] < 0) return -1;
    int s = fd_file[fd]; unsigned n = 0;
    while (fd_pos[fd] < files[s].len && n < 64) buf[n++] = files[s].data[fd_pos[fd]++];
    return (int)n;
}
void fs_close(int fd) {
    if (fd >= 0 && fd < NFD) { fd_file[fd] = -1; fd_pos[fd] = 0; fd_wr[fd] = 0; }
}
int fs_create(const char *name) {
    int slot = fs_find(name);
    if (slot >= 0 && file_ro[slot]) return -1;      /* system file cannot be overwritten */
    if (slot < 0) {
        for (int i = 0; i < NFILE; i++) if (!files[i].used) { slot = i; break; }
        if (slot < 0) return -1;
        kstrncpy(files[slot].name, name, NAMELEN);
        files[slot].used = 1; file_ro[slot] = 0;
    }
    files[slot].len = 0;
    for (int f = 0; f < NFD; f++)
        if (fd_file[f] < 0) { fd_file[f] = slot; fd_pos[f] = 0; fd_wr[f] = 1; return f; }
    return -1;
}
int fs_append(int fd, const char *buf, int len) {
    if (fd < 0 || fd >= NFD || fd_file[fd] < 0 || !fd_wr[fd]) return -1;
    int s = fd_file[fd]; int n = 0;
    while (n < len && files[s].len < DATALEN) files[s].data[files[s].len++] = buf[n++];
    return n;
}
int fs_remove(const char *name) {
    int slot = fs_find(name);
    if (slot < 0) return -1;
    if (file_ro[slot]) return -2;                   /* system file cannot be removed */
    files[slot].used = 0; files[slot].len = 0;
    for (int f = 0; f < NFD; f++) if (fd_file[f] == slot) fd_file[f] = -1;
    return 0;
}
