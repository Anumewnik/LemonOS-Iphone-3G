#!/bin/sh
# LemonOS Standard 4.2 — one-shot build for Linux / macOS
set -e
cd "$(dirname "$0")"

arm-none-eabi-gcc -mcpu=arm1176jzf-s -marm -O2 -ffreestanding -nostdlib \
    -std=gnu11 -Wall -Wextra -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -T link.ld start.S kernel.c screen.c fs.c apps.c -o kernel.elf -lgcc

echo "Build OK: kernel.elf"
echo "This is a QEMU VersatilePB build, not an iPhone 3G firmware."
echo "Run: qemu-system-arm -M versatilepb -cpu arm1176 -m 128 -kernel kernel.elf -serial mon:stdio"
