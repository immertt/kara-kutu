@echo off
rem KKFS PC testlerini derler ve calistirir. Herhangi bir klasorden calistirilabilir.
setlocal
cd /d "%~dp0"
if not exist build mkdir build

gcc -std=c11 -Wall -Wextra -pedantic -O1 -g -Iinclude -Itest_pc ^
    src\kk_crc32.c src\kk_kayit.c src\kkfs.c src\ringbuf.c src\olay.c src\kk_sdflash.c ^
    test_pc\flash_sim.c test_pc\sd_sim.c test_pc\test_main.c ^
    -o build\kkfs_test.exe
if errorlevel 1 (
    echo.
    echo DERLEME HATASI
    exit /b 1
)

build\kkfs_test.exe
exit /b %errorlevel%
