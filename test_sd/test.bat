@echo off
rem SD surucusunu (uygulama\sd_kart.c) SPI duzeyinde taklit edilen bir kartla dener. main.h: sahte HAL.
cd /d "%~dp0"
gcc -std=gnu11 -Wall -Wno-format -O1 -I. -I..\uygulama -I..\kkfs\include sd_spi_sim.c ..\uygulama\sd_kart.c -o "%TEMP%\sd_spi_sim.exe" || exit /b 1
"%TEMP%\sd_spi_sim.exe"
