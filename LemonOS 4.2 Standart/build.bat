@echo off
cd /d "%~dp0"
set "PATH=C:\arm\bin;C:\Program Files\qemu;%PATH%"
where arm-none-eabi-gcc >nul 2>nul || (echo Missing arm-none-eabi-gcc. Install the ARM GNU toolchain.& pause & exit /b 1)
where qemu-system-arm >nul 2>nul || (echo Missing QEMU. Install QEMU for ARM.& pause & exit /b 1)
arm-none-eabi-gcc -mcpu=arm1176jzf-s -marm -O2 -ffreestanding -nostdlib -fno-unwind-tables -fno-asynchronous-unwind-tables -T link.ld start.S kernel.c screen.c fs.c apps.c -o kernel.elf -lgcc
if errorlevel 1 (echo BUILD FAILED& pause& exit /b 1)
echo Build OK. This is a QEMU VersatilePB build, not an iPhone IPSW.
qemu-system-arm -M versatilepb -cpu arm1176 -m 128 -kernel kernel.elf -serial mon:stdio
pause
