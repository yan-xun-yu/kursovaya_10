@echo off
rem ============================================================
rem  flash.bat - flash blink_red_led.bin via OpenOCD + ST-LINK
rem  board: NUCLEO-F429ZI (STM32F429ZI), built-in ST-LINK/V2-1
rem ============================================================
setlocal
set TARGET=blink_red_led

set OPENOCD=D:\tools\openocd\xpack-openocd-0.12.0-7\bin\openocd.exe
set SCRIPTS=D:\tools\openocd\xpack-openocd-0.12.0-7\openocd\scripts

if not exist "%OPENOCD%" (
    echo ERROR: openocd.exe not found at "%OPENOCD%"
    exit /b 1
)
if not exist "%TARGET%.bin" (
    echo ERROR: %TARGET%.bin not found - run build.bat first.
    exit /b 1
)

echo Flashing %TARGET%.bin to 0x08000000 via ST-LINK SWD ...
"%OPENOCD%" -s "%SCRIPTS%" -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program %TARGET%.bin 0x08000000 verify reset" -c "shutdown"

if errorlevel 1 (
    echo.
    echo Flash FAILED. Check ST-LINK USB connection and WinUSB driver.
    exit /b 1
)
echo.
echo Flash OK. MCU has been reset and is running.
