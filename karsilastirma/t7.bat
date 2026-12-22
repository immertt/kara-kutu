@echo off
rem T7 (PC): KKFS ile FatFs karsilastirmasi. Sonuclar build klasorune yazilir, sonra ekrana basilir (~1 dakika).
setlocal enabledelayedexpansion
cd /d "%~dp0"
if not exist build mkdir build
gcc -std=c11 -O2 -w -c ..\uygulama\fatfs\ff.c -o build\ff.o || exit /b 1
gcc -std=c11 -Wall -Wextra -O2 -I..\kkfs\include -I..\kkfs\test_pc t7_fatfs.c ..\kkfs\src\kk_crc32.c ..\kkfs\src\kk_kayit.c ^
    ..\kkfs\src\kkfs.c ..\kkfs\src\kk_sdflash.c ..\kkfs\test_pc\sd_sim.c build\ff.o -o build\t7.exe || exit /b 1
for %%s in (0 1 10 9999) do (
    build\t7.exe %%s 0 0 1
    for %%m in (0 1 2) do build\t7.exe %%s %%m 10000 2026
)
