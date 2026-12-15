# LemonOS-Iphone-3G
A hobby operating system written from scratch in C and ARM assembly. Boots on QEMU ARM1176 with preemptive multitasking, MMU protection, syscalls and a graphical console.
# 🍋 LemonOS (LOS)

**Version 2.0.0** — a hobby operating system written from scratch in C and ARM assembly.

No libraries, no bootloader borrowed from anywhere, no Linux underneath. LemonOS boots
on a bare ARM1176 CPU, sets up its own stacks and page tables, switches to user mode,
and runs its own processes on top of its own syscalls.

Built as a learning project to understand how an operating system actually works —
and, eventually, to run on real hardware (iPhone 3G).

![screenshot](docs/screenshot.png)

---

## Features

**Kernel**
- Boots from reset: vector table relocated to `0x0`, separate SVC / IRQ stacks
- Preemptive round-robin scheduler, full context switch inside the IRQ handler
- SP804 timer + PL190 VIC interrupt controller, 10 Hz tick
- Software interrupts for voluntary `yield()`
- 22 system calls invoked via the ARM `svc` instruction

**Memory**
- ARMv6 MMU with 1 MB section mappings, identity map, I/D caches enabled
- Domain- and AP-based protection:
  - kernel text — read/execute only for user
  - kernel data — **inaccessible** from user mode
  - peripherals — kernel only, user must go through syscalls
- Data abort handler decodes `DFSR` / `DFAR`, reports the fault, kills the offending
  process and resumes another one — the kernel survives

**Userspace**
- All applications run in ARM USR mode
- Process table with `spawn` / `kill` / `ps`
- Shell with command history (↑/↓) and inline line editing (←/→)
- Full-screen text-mode **file manager** with arrow navigation

**Graphics**
- PL110 CLCD driver, 640×480 @ 16 bpp
- Hand-drawn 5×7 bitmap font — upper case, lower case, digits, punctuation.
  Glyphs are stored as ASCII art in the source, so any letter can be redrawn by hand.
- Graphical console with scrolling, cursor and a live status bar

**Filesystem**
- In-memory ramdisk: 8 files × 512 bytes
- `open` / `read` / `write` / `create` / `close` / `remove`
- Read-only flag protects system files

---

## Quick start

**Requirements**
- [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) (`arm-none-eabi-gcc`)
- [QEMU for Windows](https://qemu.weilnetz.de/w64/) — use the **11.1.0** installer; some newer
  builds ship with missing OpenSSL DLLs

**Build & run**

```bat
build.bat
```

Or manually:

```sh
arm-none-eabi-gcc -mcpu=arm1176jzf-s -marm -O2 -ffreestanding -nostdlib \
  -fno-unwind-tables -fno-asynchronous-unwind-tables \
  -T link.ld start.S kernel.c screen.c fs.c apps.c -o kernel.elf -lgcc

qemu-system-arm -M versatilepb -cpu arm1176 -m 128 \
  -kernel kernel.elf -serial mon:stdio
```

The serial console lives in your terminal, graphics in a QEMU window.
Exit QEMU with **Ctrl+A**, then **X**.

---

## Shell commands

| Command | Description |
|---|---|
| `help` | list commands |
| `about` | version info |
| `ls` | list files with sizes |
| `fm` | full-screen file manager |
| `cat <file>` | print file contents |
| `echo <text> > <file>` | create / overwrite a file |
| `rm <file>` | delete a file |
| `ps` | process list |
| `progs` | available programs |
| `spawn <name>` | start a process |
| `kill <pid>` | terminate a process |
| `ticks` | uptime |
| `sys` | syscall / abort counters |
| `gfx` | colour bar demo |
| `regs` | SCTLR / DACR / TTBR0 |
| `mirror` | virtual memory demo: two addresses, one physical page |
| `clear`, `cls` | clear the console |
| `crash`, `peek`, `poke`, `hw` | deliberate faults — see the protection work |

---

## Source layout

```
start.S    entry point, vectors, context switch, syscall entry, MMU enable
los.h      shared constants, structures, prototypes
kernel.c   scheduler, process table, syscalls, MMU setup, abort handler
screen.c   font, framebuffer driver, graphical console
fs.c       ramdisk filesystem
apps.c     user-mode library, shell, file manager, built-in programs
link.ld    memory map
build.bat  build + run
```

---

## Things worth looking at

**Context switch** (`start.S`) — the whole trick is one instruction. The IRQ stub saves
the interrupted task's registers, user stack and `SPSR`, asks the scheduler which
context to load, then `mov sp, r0` moves the CPU onto a different task's saved state
and the exception return lands inside a different program.

**Memory protection** (`kernel.c`, `mmu_init`) — kernel data lives in domain 1 marked
*client* with `AP=01`, so user-mode access raises a permission fault. Everything else
stays in domain 0 marked *manager*. Verified on real register values: `SCTLR.XP=0`
confirms the classic AP encoding is in effect.

**Fault handling** (`kernel.c`, `c_data_abort`) — reads `DFAR` for the address and
`DFSR` for the cause, distinguishes *translation fault* (`0x5`, page not mapped) from
*permission fault* (`0xD`, mapped but forbidden), and the `WnR` bit tells read from
write. The faulting process is killed and another one is resumed directly from the
handler.

---

## Security demo

LemonOS ships with a deliberately hostile program:

```
> spawn virus
```

It tries to fork-bomb the process table, wipe system files, scribble over other
processes' memory and vandalise the screen. Two defences are built in:

- only the shell (pid 0) may spawn processes → the fork bomb dies
- system files are read-only → `rm readme.txt` returns `read-only file`

What it **cannot** do: read or write kernel memory, touch hardware directly, or crash
the kernel. What it **can** still do: write to other processes' memory, because they
currently share one address space. Fixing that is the next milestone.

---

## Limitations

This is an educational kernel, not a production system.

- **No per-process address spaces yet** — all user processes share one memory region
- Ramdisk only: nothing survives a reboot
- No networking, no persistent storage, no mouse
- Programs are compiled into the kernel image; there is no external executable format yet
- Runs in QEMU only — not yet on real hardware

---

## Roadmap

- [x] 2.0.0 — processes, lowercase font, status bar, command history, file manager
- [ ] 2.1.0 — process isolation: a page table per process
- [ ] 2.2.0 — `.LEX` executable format and loader
- [ ] 2.3.0 — SD card block device, on-disk filesystem, installer
- [ ] 3.0.0 — mouse (PL050) and a windowed GUI
- [ ] Port to iPhone 3G (S5L8900) via OpeniBoot

---

## Why

Because reading about schedulers and page tables is not the same as writing one and
watching it hang. Every feature here was added one at a time, debugged against real
register dumps, and made to work.

The long-term target is an iPhone 3G: its bootrom is permanently exploitable (24kpwn),
and OpeniBoot can load unsigned code. The userspace side of LemonOS is already
hardware-independent — porting means rewriting the drivers, not the applications.

---

## License

MIT (or pick whichever you prefer).
