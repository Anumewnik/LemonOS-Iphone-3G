@echo off
cd /d "%~dp0"
set "PATH=C:\arm\bin;C:\Program Files\qemu;%PATH%"
arm-none-eabi-gcc -mcpu=arm1176jzf-s -marm -O2 -ffreestanding -nostdlib -fno-unwind-tables -fno-asynchronous-unwind-tables -T link.ld start.S kernel.c -o kernel.elf -lgcc
if errorlevel 1 (
    echo BUILD FAILED
    pause
    exit /b 1
)
echo Build OK. Exit QEMU: Ctrl+A then X
qemu-system-arm -M versatilepb -cpu arm1176 -m 128 -kernel kernel.elf -serial mon:stdio
pause