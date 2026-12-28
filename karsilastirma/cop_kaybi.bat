@echo off
rem T17 (PC): en kotu SD modelinde kesinti basina kayip. 10 tohum x 10.000 kesinti, ardindan iki kontrol kosusu.
setlocal
cd /d "%~dp0"
if not exist build mkdir build
gcc -std=c11 -Wall -Wextra -O2 -I..\kkfs\include -I..\kkfs\test_pc cop_kaybi.c ..\kkfs\src\kk_crc32.c ..\kkfs\src\kk_kayit.c ^
    ..\kkfs\src\kkfs.c ..\kkfs\src\kk_sdflash.c ..\kkfs\test_pc\sd_sim.c -o build\cop_kaybi.exe || exit /b 1
for %%t in (2026 1 7 42 123 999 31337 65537 271828 314159) do build\cop_kaybi.exe 2 10000 %%t
build\cop_kaybi.exe 0 10000 2026
build\cop_kaybi.exe 1 10000 2026
