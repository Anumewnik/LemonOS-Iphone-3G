# LemonOS Standard 4.2 — cross build (Linux / macOS)
#   make        build kernel.elf
#   make run    build and start QEMU (serial console on the terminal)
#   make clean

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
CFLAGS  := -mcpu=arm1176jzf-s -marm -O2 -ffreestanding -nostdlib -std=gnu11 \
           -Wall -Wextra -fno-unwind-tables -fno-asynchronous-unwind-tables
LDFLAGS := -T link.ld -nostdlib -Wl,-Map=kernel.map
OBJS    := start.o kernel.o screen.o fs.o apps.o

all: kernel.elf

kernel.elf: $(OBJS) link.ld
	$(CC) $(CFLAGS) $(OBJS) -o $@ $(LDFLAGS) -lgcc

start.o: start.S
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.c los.h
	$(CC) $(CFLAGS) -c $< -o $@

run: kernel.elf
	qemu-system-arm -M versatilepb -cpu arm1176 -m 128 -kernel kernel.elf -serial mon:stdio

clean:
	rm -f *.o kernel.elf kernel.map
